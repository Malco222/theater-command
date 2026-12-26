// The Mac's picture steps of Build your own rifle works (Tools/pacific_run/rifle-works.steps.txt): every sentence that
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
import { rifleWorksOn } from '../src/campaign/rifleworks';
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
const steps = read(`${DIR}rifle-works.steps.txt`);
const orders = steps.split('\n').filter((l) => l && !l.startsWith('#'));
const plain = (t: string): string => t.replace(/\s+/g, ' ');
const notes = plain(steps.split('\n').filter((l) => l.startsWith('#')).map((l) => l.slice(1).trim()).join(' '));
const says = (sentence: string): void => { expect(notes).toContain(plain(sentence)); };
const SHIP: string[] = [];
for (const m of read(`${SRC}Release2Ship.cpp`).matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const NAME = 'chn-1942-09-rich-without-rifles';
function load(): void {
  expect(orders).toContain(`load\t${NAME}.json\tdoes`);
  TC().load(gunzipSync(readFileSync(new URL(`${DIR}saves/${NAME}.json.gz`, import.meta.url))).toString());
  TC().r2Ship(SHIP);
}
const game = () => loadGame(TC().save().text)!;
const at = (name: string): number => game().regions.find((r) => r.name === name)!.id;
interface Card { key: string; name: string; label: string; cost: number; months: number; does: string; tip: string; ok: boolean; why: string; shelf: string }
interface Board { town: string; province: string; money: number; going: string[]; works: { label: string; value: string }[]; cards: Card[] }
const board = (town: string): Board => TC().buildBoard(at(town)) as Board;
const card = (town: string): Card => board(town).cards.find((c) => c.key === 'work:rifles')!;
const infantry = (): { name: string; state: string; why: string } => (TC().raiseBoard() as { units: { id: string; name: string; state: string; why: string }[] }).units.find((u) => u.id === 'inf')!;
const order = (town: string): { ok: boolean; name: string } => TC().order('work:rifles', at(town)) as { ok: boolean; name: string };

describe('the picture steps of Build your own rifle works say what the rules give', () => {
  it('loads its one saved game as written, with the switch on in the save and off in the ship list', () => {
    expect(orders.filter((l) => /^(start|load)\t/.test(l))).toEqual([`load\t${NAME}.json\tdoes`]);
    expect(orders).toHaveLength(29);
    says('ONE launch, 29 steps');
    expect(SHIP).not.toContain('rifleworksrule');
    says('OFF in the ship list until the owner answers the card of 26 December 2026');
    load();
    const g = game();
    expect([g.human, TC().view().date, stopOf(g), rifleWorksOn(g), TC().view().rifleworks]).toEqual(['CHN', 'September 1942', 3, true, true]);
    says('history stop 3');
    says('China, September 1942');
    expect(board('Chungking').money).toBe(35519);
    says('with 35,519 in the treasury');
  });

  it('the Infantry card is refused for rifles and points at BUILD; the card Rifle works stands on the boards of a city and of an arsenal town, and nowhere else', () => {
    load();
    expect(orders.slice(1, 4)).toEqual(['open-page\tbuilddoor', 'scroll-to\tNot enough rifles', 'close']);
    const inf = infantry();
    expect([inf.name, inf.state]).toEqual(['Infantry', 'locked']);
    expect(inf.why).toBe('Not enough rifles: this corps takes 21,300 and 200 are in store. 4,500 come in each turn, so it can be ordered in five turns. Rifle works make more: order them on BUILD, in a city or beside an arsenal.');
    says(`the card Infantry cannot be ordered and reads "${inf.why}"`);
    expect(orders.slice(4, 6)).toEqual(['open-page\tbuildboard Chungking', 'scroll-to\tRifle works']);
    const b = board('Chungking'), c = card('Chungking');
    expect([b.town, b.province, b.money]).toEqual(['Chungking', 'Chungking', 35519]);
    says('Chungking\'s BUILD board: the treasury 35,519');
    expect([c.name, c.label, c.cost, c.months, c.does, c.ok, c.why]).toEqual(['Rifle works', 'LEVEL 1', 3000, 3, 'More rifles every month.', true, '']);
    says('a card "Rifle works", LEVEL 1, 3,000, ready in 3 months, which says "More rifles every month."');
    const ends = 'Chungking has no rifle works of your own. A level makes 1,500 rifles a month while you hold the place. Works need no plot.';
    expect(c.tip.endsWith(ends)).toBe(true);
    says(`its tip ends "${ends}"`);
    // the three presses
    expect(orders.slice(6, 9)).toEqual(['press\tRifle works\tdoes', 'press\tRifle works\tdoes', 'press\tRifle works\tdoes']);
    expect(order('Chungking')).toMatchObject({ ok: true, name: 'Rifle works, level 1, at Chungking' });
    says('"Rifle works, level 1, at Chungking"');
    expect([card('Chungking').label, card('Chungking').cost]).toEqual(['LEVEL 2', 4000]);
    expect(order('Chungking').ok).toBe(true);
    expect([card('Chungking').label, card('Chungking').cost]).toEqual(['LEVEL 3', 5000]);
    says('then level 2 for 4,000 and level 3 for 5,000');
    expect(order('Chungking')).toMatchObject({ ok: true, name: 'Rifle works, level 3, at Chungking' });
    const after = board('Chungking');
    expect([after.money, after.going]).toEqual([23519, ['Rifle works, ready December 1942', 'Rifle works, ready December 1942', 'Rifle works, ready December 1942']]);
    says('The treasury reads 23,519, the board\'s list of what is going up has three lines "Rifle works, ready December 1942"');
    expect([card('Chungking').ok, card('Chungking').why]).toEqual([false, 'The rifle works at Chungking are as large as they can be.']);
    says('the card now says "The rifle works at Chungking are as large as they can be."');
    expect(order('Chungking').ok).toBe(false);
    // Hankow, a city
    expect(orders.slice(9, 11)).toEqual(['open-page\tbuildboard Hankow', 'press\tRifle works\tdoes']);
    expect([board('Hankow').province, card('Hankow').label, card('Hankow').ok]).toEqual(['Hankow', 'LEVEL 1', true]);
    expect(order('Hankow')).toMatchObject({ ok: true, name: 'Rifle works, level 1, at Hankow' });
    says('Hankow\'s board, a city: the same card at LEVEL 1, pressed once: "Rifle works, level 1, at Hankow"');
    // Chengtu, a town with no arsenal
    expect(orders.slice(11, 13)).toEqual(['open-page\tbuildboard Chengtu', 'close']);
    expect([board('Chengtu').province, card('Chengtu').ok, card('Chengtu').shelf, card('Chengtu').why]).toEqual(['Chengtu', false, 'not', 'Rifle works are built in a city or beside an arsenal: at Hankow, Kweiyang and Changteh.']);
    says('the card is greyed and says "Rifle works are built in a city or beside an arsenal: at Hankow, Kweiyang and Changteh."');
    expect(order('Chengtu').ok).toBe(false);
  });

  it('three months on the works are at work, the news says what each place makes, and the Infantry card waits one turn where it waited five', () => {
    load();
    for (const town of ['Chungking', 'Chungking', 'Chungking', 'Hankow']) expect(order(town).ok).toBe(true);
    expect(TC().view().round.bright).toBe(12);
    says('armies at the front still have moves left: the first press shows the nudge');
    expect(orders.slice(13, 22)).toEqual(['end-month', 'end-month\t\tdoes', 'close', 'end-month', 'end-month\t\tdoes', 'close', 'end-month', 'end-month\t\tdoes', 'close']);
    TC().endMonth(); TC().endMonth();
    const e = TC().endMonth() as { headlines: { text: string }[] };
    expect(TC().view().date).toBe('December 1942');
    says('The third brings December 1942');
    const news = e.headlines.map((x) => x.text).filter((t) => /rifle works/.test(t));
    expect(news).toEqual(['The rifle works at Chungking are at work at level 3: the place now makes 7,500 rifles a month.', 'The rifle works at Hankow are at work at level 1: the place now makes 1,500 rifles a month.']);
    says(`the month's news says "${news[0]}" and "${news[1]}"`);
    expect(orders.slice(22, 24)).toEqual(['open-page\tbuildboard Chungking', 'open-page\tbuilddoor']);
    expect(board('Chungking').works).toContainEqual({ label: 'Rifle works', value: 'level 3' });
    expect(board('Chungking').going).toEqual([]);
    says('among what stands, "Rifle works · level 3"');
    const why = infantry().why;
    expect(why.startsWith('Not enough rifles: this corps takes 21,300 and 13,700 are in store. 10,500 come in each turn, so it can be ordered in one turn.')).toBe(true);
    says('the card Infantry now reads "Not enough rifles: this corps takes 21,300 and 13,700 are in store. 10,500 come in each turn, so it can be ordered in one turn."');
  }, 600000);

  it('the Options steps open the shelf the switch stands on', () => {
    expect(orders.slice(-5)).toEqual(['close', 'press\tMENU', 'press\tOPTIONS', 'press\tTOWNS AND TRADE', 'press\tBACK TO THE WAR']);
    expect(read(`${SRC}Campaign/CampaignPlayerController.cpp`)).toContain('Add(TEXT("rifleworksrule"), TEXT("Build your own rifle works")');
    expect(read(`${SRC}Campaign/CampaignOptionShelves.h`)).toContain('{ TEXT("rifleworksrule"), TEXT("towns") }');
    expect(read(`${SRC}Campaign/CampaignOptionShelves.h`)).toContain('{ TEXT("towns"), TEXT("TOWNS AND TRADE")');
    says('the switch "Build your own rifle works" reads ON');
  });
});
