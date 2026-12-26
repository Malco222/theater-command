// The Mac's picture steps of Cities are not stormed from the sea (Tools/pacific_run/city-shore.steps.txt): every sentence
// that file tells the Mac's reader to look for is asked of the rules here, on the saved game that lies gzipped beside
// it, loaded as the 3D game loads it (the ship list's ON rows, of which this rule is not one: the saved game carries
// its switch), so that a change of words, or a rules change that moves the scene, is seen here before a Mac run is read
// against a stale file.
import { vi } from 'vitest';
// (the save is of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { loadGame } from '../src/campaign/save';
import { cityShoreOn } from '../src/campaign/cityshore';
import { stopOf } from '../src/campaign/history';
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
const steps = read(`${DIR}city-shore.steps.txt`);
const orders = steps.split('\n').filter((l) => l && !l.startsWith('#'));
const plain = (t: string): string => t.replace(/\s+/g, ' ');
const notes = plain(steps.split('\n').filter((l) => l.startsWith('#')).map((l) => l.slice(1).trim()).join(' '));
const says = (sentence: string): void => { expect(notes).toContain(plain(sentence)); };
const SHIP: string[] = [];
for (const m of read(`${SRC}Release2Ship.cpp`).matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const NAME = 'jap-1941-01-manila-is-held';
function load(): void {
  expect(orders).toContain(`load\t${NAME}.json\tdoes`);
  TC().load(gunzipSync(readFileSync(new URL(`${DIR}saves/${NAME}.json.gz`, import.meta.url))).toString());
  TC().r2Ship(SHIP);
}
const game = () => loadGame(TC().save().text)!;
const at = (name: string) => game().regions.find((x) => x.name === name)!;
const xi = () => game().corps.find((c) => c.nat === 'JAP' && !c.dead && c.name === 'XI Corps')!;
interface Reach { ports: number[]; beaches: number[] }
const blue = (ids: number[]): number[] => { const r = TC().seaReach(ids) as Reach; return [...r.ports, ...r.beaches]; };
interface Card { ok: boolean; name: string; lines: string[] }

describe('the picture steps of Cities are not stormed from the sea say what the rules give', () => {
  it('loads its one saved game as written, with the switch on in the save and off in the ship list', () => {
    expect(orders.filter((l) => /^(start|load)\t/.test(l))).toEqual([`load\t${NAME}.json\tdoes`]);
    expect(orders).toHaveLength(14);
    says('ONE launch, 14 steps');
    // (the row is on by the coordinator's choice of 26 December 2026, and the saved game carries the switch itself)
    expect(SHIP).toContain('cityshorerule');
    says('ON in the ship list since 26 December 2026 by the coordinator\'s choice while the owner\'s card stood unanswered');
    load();
    const g = game();
    expect([g.human, TC().view().date, stopOf(g), g.nations.JAP.atWar.includes('USA'), cityShoreOn(g), TC().view().cityShore]).toEqual(['JAP', 'January 1941', 3, true, true, true]);
    says('history stop 3');
    says('Japan, January 1941, at war with the United States since this month');
  });

  it('XI Corps at Hainan: the shores beside Manila are offered, the held city is not', () => {
    load();
    const c = xi();
    expect(orders).toContain('select-unit\tXI Corps');
    expect(at('Hainan').id).toBe(c.reg);
    const beside = game().corps.filter((o) => o.nat === 'JAP' && !o.dead && o.reg === c.reg && o.id !== c.id).map((o) => o.name);
    expect(beside).toEqual(['14th Army (48th Division)']);
    says('at Hainan, where it waits with the 48th Division');
    expect(orders).toContain('press\tBY SEA\tdoes');
    expect(orders).toContain('look-at\tManila near');
    const shores = blue([c.id]);
    expect(['Manila', 'Lingayen', 'Bataan', 'Legaspi'].map((n) => shores.includes(at(n).id))).toEqual([false, true, true, true]);
    says('Lingayen, Bataan and Legaspi are tinted; Manila itself, which American troops hold, is NOT');
    expect(game().corps.some((o) => o.nat === 'USA' && !o.dead && o.reg === at('Manila').id)).toBe(true);
  });

  it('a right-click on Manila is refused with the way round; Lingayen opens the landing card', () => {
    load();
    const c = xi();
    expect(orders).toContain('order-province\tManila');
    const why = (TC().bySeaWhy([c.id], at('Manila').id) as { why: string }).why;
    expect(why).toBe('American troops hold the city of Manila, and no force storms a held city straight from its ships. Land on a shore beside it, at Lingayen, Bataan or Legaspi, and march in.');
    says(`"${why}"`);
    expect(orders).toContain('order-province\tLingayen\tcard');
    const card = TC().landingPlan([c.id], at('Lingayen').id) as Card;
    expect([card.ok, card.name]).toEqual([true, 'Lingayen']);
    says('the card "Land at Lingayen?" opens');
    expect(card.lines[0]).toBe('War was declared this month: the defenders are caught unready, and no fleet can stop the crossing.');
    says(`"${card.lines[0]}"`);
    expect(card.lines.join(' ')).toMatch(/at odds of 66\.\d to 1/);
    const both = game().corps.filter((o) => o.nat === 'JAP' && !o.dead && o.reg === c.reg).map((o) => o.id);
    expect((TC().landingPlan(both, at('Lingayen').id) as Card).lines.join(' ')).toMatch(/at odds of 86\.\d to 1/);
    says('66 to 1 for XI Corps alone, 86 to 1 with the 48th Division beside it');
  });

  it('the landing takes Lingayen, the month ends on the second press, and Manila is still American', () => {
    load();
    const c = xi();
    expect(orders).toContain('press\tSEND THEM IN\tdoes');
    const r = TC().landOn([c.id], at('Lingayen').id) as { ok: boolean; taken: boolean; note: string };
    expect([r.ok, r.taken, r.note.startsWith('The landing at Lingayen has succeeded: the troops are ashore.')]).toEqual([true, true, true]);
    says('"The landing at Lingayen has succeeded: the troops are ashore."');
    expect([at('Lingayen').ctrl, at('Manila').ctrl]).toEqual(['JAP', 'USA']);
    // (the switch the Options steps look for, on the shelf they open)
    expect(orders).toContain('press\tTHE SEA');
    expect(read(`${SRC}Campaign/CampaignPlayerController.cpp`)).toContain('Add(TEXT("cityshorerule"), TEXT("Cities are not stormed from the sea")');
    expect(read(`${SRC}Campaign/CampaignOptionShelves.h`)).toContain('{ TEXT("cityshorerule"), TEXT("armies") }');
    expect(read(`${SRC}Campaign/CampaignOptionShelves.h`)).toContain('{ TEXT("sea"), TEXT("THE SEA")');
    says('the switch "Cities are not stormed from the sea" reads ON');
    // (armies without orders: the first end-month shows the nudge, the second ends the month)
    const round = TC().view().round as { bright: number; question: string };
    // (One fewer since 26 December 2026: the 48th Division at Hainan has a landing of the southern plan, a row of its own on the chief's list.)
    expect([round.bright, round.question]).toEqual([24, '24 armies still have moves left: 23 at the front and 1 newly raised']);
    says('24 armies still have moves left: the first press shows the nudge');
    expect(orders.filter((l) => l.startsWith('end-month'))).toEqual(['end-month', 'end-month\t\tdoes']);
    TC().endMonth();
    expect([TC().view().date, at('Lingayen').ctrl, at('Manila').ctrl, TC().view().cityShore]).toEqual(['February 1941', 'JAP', 'USA', true]);
    says('February 1941: Japanese troops hold Lingayen, and Manila is still American');
  });
});
