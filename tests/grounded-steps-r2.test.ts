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
const fleets = (): Entry[] => page().sections.find((s) => s.heading === 'YOUR FLEETS AT SEA')?.rows ?? [];
const out = (): { heading: string; titles: string[] } => { const s = page().sections.find((x) => x.heading.startsWith('GOES OUT'))!; return { heading: s.heading.replace(/\s+/g, ' '), titles: s.rows.map((r) => r.title.replace(/\s+/g, ' ')) }; };
const resting = (): string[] => game().airFleets.filter((f) => f.nat === 'JAP' && f.mission === 'rest').map((f) => f.name);

describe('the picture steps of Grounded aircraft burn less say what the rules give', () => {
  it('loads its one saved game as written, with the switch on in the save and off in the ship list', () => {
    expect(orders.filter((l) => /^(start|load)\t/.test(l))).toEqual([`load\t${NAME}.json\tdoes`]);
    expect(orders).toHaveLength(14);
    says('ONE launch, 14 steps');
    // (the row is on by the coordinator's choice of 26 December 2026, and the saved game carries the switch itself)
    expect(SHIP).toContain('groundedrule');
    says('ON in the ship list since 26 December 2026 by the coordinator\'s choice while the owner\'s card stood unanswered');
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
    expect(page().headline).toBe('Enough for 2.3 months at this rate: empty in July');
    says('headed "Enough for 2.3 months at this rate: empty in July"');
    const rows = can(), mine = rows.findIndex((r) => r.buttons.some((b) => b.act === 'ground:down'));
    // (the playtest of 25 December 2026: what the fleets would save in harbour ranks with the other gains, above it)
    // (26 December 2026: each row says what it is before its figure, and the fleets' row counts what the lanes would lose)
    const plain = (t: string): string => t.replace(/\s+/g, ' ');
    expect(rows.map((r) => plain(r.title)).slice(0, 4)).toEqual(['Oilfields within reach \u00B7 up to 6.6 a month', 'Fleets into harbour \u00B7 up to 2.7 a month', 'Quiet air groups \u00B7 up to 2.2 a month', 'Raiders on the southern oil lane \u00B7 up to 1 a month']);
    const ships = 'Ships at sea burn 4.2 a month, and in harbour they would burn 1.1: bring home the fleets that guard nothing. A fleet on a lane\'s sea keeps raiders off its cargoes, and with your aircraft keeps that sea open. Each fleet at sea has its own order below.';
    expect([rows[1].lines.join(' '), rows[1].buttons]).toEqual([ships, []]);
    says(`The second entry is titled "Fleets into harbour \u00B7 up to 2.7 a month" and reads: "${ships}"`);
    expect(mine).toBe(2);
    says('The third entry is titled "Quiet air groups \u00B7 up to 2.2 a month"');
    const text = rows[mine].lines.join(' ');
    expect(text).toBe('Aircraft burn 13.9 a month. Five air groups on patrol (720 aircraft) have had nothing to fly at since last month: no battle and no raid within their reach, and no raid of their own. Stood down they would fly nothing until you put them back on patrol, and from next month burn a quarter, 2.2 a month less.');
    says(`"${text}"`);
    expect(rows[mine].buttons.map((b) => b.label)).toEqual(['STAND DOWN THE QUIET GROUPS']);
    says('the button STAND DOWN THE QUIET GROUPS');
    const sea = fleets();
    expect(sea.map((r) => [r.title.replace(/\s+/g, ' '), r.buttons.map((b) => b.label)])).toEqual([['2nd Fleet · 1.9', ['INTO HARBOUR']], ['3rd Fleet · 1.2', ['INTO HARBOUR']], ['4th Fleet · 0.8', ['INTO HARBOUR']], ['China Area Fleet · 0.3', ['INTO HARBOUR']]]);
    says('the block YOUR FLEETS AT SEA lists four fleets, each with the button INTO HARBOUR: "2nd Fleet · 1.9", "3rd Fleet · 1.2", "4th Fleet · 0.8" and "China Area Fleet · 0.3"');
    const first = 'Escorting the southern oil lane in the Luzon Sea, from Palembang. In harbour it would burn 0.5 a month, 1.4 less. Without it your lanes would bring 0.2 a month less oil as things stand, so it would save 1.3 in all.';
    expect(sea[0].lines.join(' ')).toBe(first);
    says(`The first reads "${first}"`);
    expect(out()).toMatchObject({ heading: 'GOES OUT EACH MONTH · 24.6' });
    expect(out().titles).toContain('Aircraft · 13.9');
    says('GOES OUT EACH MONTH · 24.6 with the line "Aircraft · 13.9"');
  });

  it("the order stands them down, and the page says this month's oil is still theirs in full", () => {
    load();
    expect(orders).toContain('press\tSTAND DOWN THE QUIET GROUPS\tdoes');
    const did = TC().act('ground:down') as { ok: boolean; note: string; open: string };
    expect([did.ok, did.open]).toEqual([true, 'oil']);
    expect(did.note).toBe('Five air groups stand down: 1st Air Brigade, 8th Air Brigade, 2nd Air Division and 2 more. They fly nothing until they are put back on patrol, and from next month burn 2.2 a month less.');
    says(`"${did.note}"`);
    expect(resting().sort()).toEqual(['14th Air Brigade', '15th Air Brigade', '1st Air Brigade', '2nd Air Division', '8th Air Brigade']);
    // (26 December 2026, the rest counts from the month after the order: the headline and the books stand as they were)
    expect(page().headline).toBe('Enough for 2.3 months at this rate: empty in July');
    says('still headed "Enough for 2.3 months at this rate: empty in July"');
    const mine = can().find((r) => r.buttons.some((b) => b.act === 'ground:up'))!;
    expect([mine.title, mine.lines.join(' '), mine.buttons.map((b) => b.label)]).toEqual(['Where it goes', "Five air groups (720 aircraft) stand down by this month's order: 2.9 a month until next month, then 0.7.", ['ALL BACK ON PATROL']]);
    says('under "Where it goes" and reads "Five air groups (720 aircraft) stand down by this month\'s order: 2.9 a month until next month, then 0.7."');
    says('with the button ALL BACK ON PATROL');
    expect(out().heading).toBe('GOES OUT EACH MONTH · 24.6');
    expect(out().titles).toContain('Aircraft · 13.9');
    expect(out().titles.some((t) => t.startsWith('Aircraft stood down'))).toBe(false);
    says('GOES OUT EACH MONTH · 24.6 still has the one line "Aircraft · 13.9"');
  });

  // (26 December 2026, joined with the campaign's line: the Chinese now take Hankow back that month, within reach of a
  // third group that stands down, so the scene is of three groups and two fights.)
  it('the month ends on the second press, fighting finds three of them on the ground, and the order for those three alone puts them back', () => {
    load();
    expect(TC().view().round.bright).toBe(22);
    says('22 armies at the front still have moves left: the first press shows the nudge');
    expect(orders.filter((l) => l.startsWith('end-month'))).toEqual(['end-month', 'end-month\t\tdoes']);
    TC().act('ground:down');
    const e = TC().endMonth() as { month?: { lead?: { headline?: string } } };
    expect(TC().view().date).toBe('May 1943');
    expect(e.month?.lead?.headline).toBe('Hankow is lost');
    says('May 1943, and the month\'s card, which leads "Hankow is lost"');
    const amber = list().filter((r) => r.tone === 1).map((r) => r.t), oil = amber.indexOf('OIL RUNS OUT IN 1 MONTH');
    expect(amber.slice(oil, oil + 2)).toEqual(['OIL RUNS OUT IN 1 MONTH', '3 STOOD-DOWN AIR GROUPS MISSED A FIGHT']);
    says('both in amber: OIL RUNS OUT IN 1 MONTH, and under it 3 STOOD-DOWN AIR GROUPS MISSED A FIGHT');
    const row = list().find((r) => r.t === '3 STOOD-DOWN AIR GROUPS MISSED A FIGHT')!;
    expect(row.k).toBe('page:oil');
    const begins = '1st Air Brigade, 2nd Air Division and 15th Air Brigade stand down to save oil, and since last month there was fighting within their reach: a battle at Hankow and a raid on Batavia.';
    expect(row.tip.startsWith(begins)).toBe(true);
    says(`its tip begins "${begins}"`);
    expect(orders).toContain('press\t3 STOOD-DOWN AIR GROUPS MISSED A FIGHT');
    // (the playtest of 25 December 2026: the row names the order that puts back the groups it names)
    expect(row.tip).toContain('Put them back on patrol with BACK ON PATROL NEAR THE FIGHTING, which leaves the others down, or ALL BACK ON PATROL on the OIL page');
    expect(page().headline).toBe('Enough for 1.2 months at this rate: empty in July');
    says('headed "Enough for 1.2 months at this rate: empty in July"');
    const mine = can().find((r) => r.buttons.some((b) => b.act === 'ground:up'))!;
    // (the month has turned: the five now burn their quarter, on a line of their own)
    expect(mine.lines.join(' ').startsWith('Five air groups (720 aircraft) stand down and burn 0.7 a month in place of 2.9.')).toBe(true);
    says('now begins "Five air groups (720 aircraft) stand down and burn 0.7 a month in place of 2.9."');
    expect(out().titles).toContain('Aircraft stood down · 0.7');
    says('GOES OUT EACH MONTH has the line "Aircraft stood down · 0.7"');
    expect(mine.lines.join(' ').endsWith('Since last month there was fighting within reach of 1st Air Brigade, 2nd Air Division and 15th Air Brigade.')).toBe(true);
    says('and ends "Since last month there was fighting within reach of 1st Air Brigade, 2nd Air Division and 15th Air Brigade."');
    expect(mine.buttons.map((b) => [b.label, b.act])).toEqual([['BACK ON PATROL NEAR THE FIGHTING', 'ground:near'], ['ALL BACK ON PATROL', 'ground:up']]);
    says('with two buttons beside it: BACK ON PATROL NEAR THE FIGHTING and ALL BACK ON PATROL');
    expect(orders).toContain('press\tBACK ON PATROL NEAR THE FIGHTING\tdoes');
    const up = TC().act('ground:near') as { ok: boolean; note: string; open: string };
    expect([up.ok, up.open, up.note]).toEqual([true, 'oil', 'Three air groups are back on patrol: 1st Air Brigade, 2nd Air Division and 15th Air Brigade. Two air groups still stand down.']);
    says('"Three air groups are back on patrol: 1st Air Brigade, 2nd Air Division and 15th Air Brigade. Two air groups still stand down."');
    expect(resting().sort()).toEqual(['14th Air Brigade', '8th Air Brigade']);
    expect(can().find((r) => r.buttons.some((b) => b.act === 'ground:up'))!.buttons.map((b) => b.label)).toEqual(['ALL BACK ON PATROL']);
    says('the entry keeps the one button ALL BACK ON PATROL');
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
