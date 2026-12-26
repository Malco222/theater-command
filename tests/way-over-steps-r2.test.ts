// The Mac's picture steps of The way to an enemy overseas (Tools/pacific_run/way-over.steps.txt): every sentence that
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
import { stopOf } from '../src/campaign/history';
import { loadGame } from '../src/campaign/save';
import { wayOverOn } from '../src/campaign/wayoverrule';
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
const steps = read(`${DIR}way-over.steps.txt`);
const orders = steps.split('\n').filter((l) => l && !l.startsWith('#'));
const plain = (t: string): string => t.replace(/\s+/g, ' ');
const notes = plain(steps.split('\n').filter((l) => l.startsWith('#')).map((l) => l.slice(1).trim()).join(' '));
const says = (sentence: string): void => { expect(notes).toContain(plain(sentence)); };
const SHIP: string[] = [];
for (const m of read(`${SRC}Release2Ship.cpp`).matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const NAME = 'usa-1944-07-no-way-to-japan';
function load(): void {
  expect(orders).toContain(`load\t${NAME}.json\tdoes`);
  TC().load(gunzipSync(readFileSync(new URL(`${DIR}saves/${NAME}.json.gz`, import.meta.url))).toString());
  TC().r2Ship(SHIP);
}
const game = () => loadGame(TC().save().text)!;
interface Entry { title: string; lines: string[]; tones: string[]; buttons: { label: string; act: string }[] }
interface Page { title: string; headline: string; note: string; sections: { heading: string; text: string; rows: Entry[] }[] }
const page = (): Page => TC().page('moves') as Page;
const way = (): Page['sections'][number] => page().sections.find((s) => s.heading === 'THE WAY TO JAPAN')!;
const REST = '16 corps wait in the rear, and no place at the front has room';

describe('the picture steps of The way to an enemy overseas say what the rules give', () => {
  it('loads its one saved game as written, with the switch on in the save and off in the ship list', () => {
    expect(orders.filter((l) => /^(start|load)\t/.test(l))).toEqual([`load\t${NAME}.json\tdoes`]);
    expect(orders).toHaveLength(17);
    says('ONE launch, 17 steps');
    // (the row is on by the coordinator's choice of 26 December 2026, and the saved game carries the switch itself)
    expect(SHIP).toContain('wayoverrule');
    says('ON in the ship list since 26 December 2026 by the coordinator\'s choice while the owner\'s card stood unanswered');
    load();
    const g = game();
    expect([g.human, TC().view().date, stopOf(g), wayOverOn(g), TC().view().wayover]).toEqual(['USA', 'July 1944', 3, true, true]);
    says('America, July 1944');
  });

  it('MOVE THE ARMY names the crossing, and the press makes it the plan', () => {
    load();
    expect(orders).toContain('open-page\tmoves');
    const p = page(), s = way(), [row] = s.rows;
    expect(p.headline).toBe(`A way to Japan by sea. 2 shores you could land on. ${REST}. 10 corps at Pittsburgh, Appalachia, Virginia and 2 more places could go by sea`);
    says(`headed "${p.headline}"`);
    expect(p.sections.slice(0, 2).map((x) => x.heading.replace(/\s+\u00B7.*$/, ''))).toEqual(['THE WAY TO JAPAN', 'SHORES YOU COULD LAND ON']);
    says('Its first block is headed THE WAY TO JAPAN, over SHORES YOU COULD LAND ON');
    says(`"${s.text}"`);
    expect(row.title).toBe('Honolulu to Kushiro  \u00B7  six marches from Tokyo');
    says('titled "Honolulu to Kushiro \u00B7 six marches from Tokyo"');
    expect(row.lines).toHaveLength(6);
    for (const line of row.lines) says(`"${line}"`);
    expect(row.tones).toEqual(['', 'amber', '', 'amber', '', 'muted']);
    expect(row.buttons.map((b) => b.label)).toEqual(['MAKE THIS THE PLAN', 'GO THERE']);
    says('Beside it two buttons: MAKE THIS THE PLAN and GO THERE');
    expect(orders).toContain('press\tMAKE THIS THE PLAN\tdoes');
    const did = TC().act(row.buttons[0].act) as { ok: boolean; note: string };
    expect(did.ok).toBe(true);
    says(`"${did.note}"`);
    const q = page(), now = way(), [then] = now.rows;
    expect(q.headline).toBe(`Your landing at Kushiro is being prepared. 2 shores you could land on. ${REST}. 10 corps in Appalachia, Pittsburgh, Buffalo and 2 more places could go by sea`);
    says(`headed now "${q.headline}"`);
    expect(now.text).toContain('This is how your plan stands.');
    says('the block says "This is how your plan stands."');
    says(`third line reads "${then.lines[2]}"`);
    says(`its fifth "${then.lines[4]}"`);
    expect(then.tones[5]).toBe('good');
    says(`its last line, in green, "${then.lines[5]}"`);
    expect(then.buttons.map((b) => b.label)).toEqual(['DROP THE PLAN', 'PICK UP THE ARMY', 'GO THERE']);
    says('its buttons are now DROP THE PLAN, PICK UP THE ARMY and GO THERE');
    expect(orders).toContain('press\tGO THERE');
    expect(then.buttons[2].act).toBe(`goto:region:${game().regions.find((r) => r.name === 'Kushiro')!.id}`);
  }, 120000);

  it('the month ends on the second press, the battle fleet stands off the beach, and the plan can be dropped', () => {
    load();
    expect(TC().view().round.bright).toBe(3);
    says('three armies at the front still have moves left: the first press shows the nudge');
    expect(orders.filter((l) => l.startsWith('end-month'))).toEqual(['end-month', 'end-month\t\tdoes']);
    TC().act(way().rows[0].buttons[0].act);
    TC().endMonth();
    expect(TC().view().date).toBe('August 1944');
    says('the second ends the month. August 1944');
    const fleet = game().fleets.find((f) => f.name === 'Pacific Fleet')!;
    expect(orders).toContain(`open-page\tfleet:${fleet.id}`);
    const fp = TC().page(`fleet:${fleet.id}`) as Page;
    expect([fp.title, fp.headline]).toEqual(['PACIFIC FLEET', 'Patrolling the waters off the Kuriles']);
    says('PACIFIC FLEET, headed "Patrolling the waters off the Kuriles"');
    for (const part of ['Your admirals sent the Pacific Fleet into the waters off the Kuriles', 'Your admirals: it stands off the Kuriles, off the beach your army means to land on.']) { expect(fp.note).toContain(part); says(`"${part}"`); }
    const [row] = way().rows;
    expect(row.lines[1]).toBe('You can see nobody at Kushiro. This force would get ashore, and what comes after could go either way.');
    says(`second line now reads "${row.lines[1]}"`);
    says(`its third "${row.lines[2]}"`);
    expect(row.tones[3]).toBe('amber');
    says(`its fourth, in amber, "${row.lines[3]}"`);
    expect(orders).toContain('press\tDROP THE PLAN\tdoes');
    const did = TC().act('moves:way:drop') as { ok: boolean; note: string };
    expect(did.ok).toBe(true);
    says(`"${did.note}"`);
    expect(way().rows[0].buttons[0].label).toBe('MAKE THIS THE PLAN');
    says('The entry has the button MAKE THIS THE PLAN again');
  }, 600000);

  it('the Options steps open the shelf the switch stands on', () => {
    expect(orders.slice(-4)).toEqual(['press\tMENU', 'press\tOPTIONS', 'press\tARMIES AND SUPPLY', 'press\tBACK TO THE WAR']);
    expect(read(`${SRC}Campaign/CampaignPlayerController.cpp`)).toContain('Add(TEXT("wayoverrule"), TEXT("The way to an enemy overseas")');
    expect(read(`${SRC}Campaign/CampaignOptionShelves.h`)).toContain('{ TEXT("wayoverrule"), TEXT("armies") }');
    expect(read(`${SRC}Campaign/CampaignOptionShelves.h`)).toContain('{ TEXT("armies"), TEXT("ARMIES AND SUPPLY")');
    says('the switch "The way to an enemy overseas" reads ON');
  });
});
