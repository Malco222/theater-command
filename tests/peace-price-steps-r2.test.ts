// The Mac's picture steps of Peace at a price (Tools/pacific_run/peace-price.steps.txt): every sentence that file
// tells the Mac's reader to look for is asked of the rules here, on the saved game that lies gzipped beside it, loaded
// as the 3D game loads it (the ship list's ON rows, of which this rule is one since the owner's pick of 25 December 2026;
// the saved game carries its switch too),
// so that a change of words, or a rules change that moves the scene, is seen here before a Mac run is read against a
// stale file.
import { vi } from 'vitest';
// (the save is of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { cedeSet } from '../src/campaign/cedepeace';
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
const steps = read(`${DIR}peace-price.steps.txt`);
const orders = steps.split('\n').filter((l) => l && !l.startsWith('#'));
const plain = (t: string): string => t.replace(/\s+/g, ' ');
const notes = plain(steps.split('\n').filter((l) => l.startsWith('#')).map((l) => l.slice(1).trim()).join(' '));
const says = (sentence: string): void => { expect(notes).toContain(plain(sentence)); };
const SHIP: string[] = [];
for (const m of read(`${SRC}Release2Ship.cpp`).matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const NAME = 'jap-1944-06-manchuria-falling';
function load(): void {
  TC().load(gunzipSync(readFileSync(new URL(`${DIR}saves/${NAME}.json.gz`, import.meta.url))).toString());
  TC().r2Ship(SHIP);
}
const game = () => loadGame(TC().save().text)!;
interface Entry { nat: string; title: string; lines: string[]; tones: string[]; buttons: { label: string; act: string; tip: string; danger?: boolean }[] }
interface Page { title: string; headline: string; sections: { heading: string; rows: Entry[] }[] }
const page = (): Page => TC().page('peace') as Page;
const block = (heading: string): Entry[] => page().sections.find((s) => s.heading === heading)?.rows ?? [];

describe('the picture steps of Peace at a price say what the rules give', () => {
  it('loads its one saved game as written, with the switch on in the save and in the ship list', () => {
    expect(orders.filter((l) => /^(start|load)\t/.test(l))).toEqual([`load\t${NAME}.json\tdoes`]);
    expect(orders).toHaveLength(13);
    says('ONE launch, 13 steps');
    // (the row is on by the owner's pick; the saved game carries the switch as well, so the scene leans on neither alone)
    expect(SHIP).toContain('cederule');
    says('ON in the ship list by the owner\'s pick of 25 December 2026');
    load();
    const g = game();
    expect([g.human, TC().view().date, stopOf(g), cedeSet(g), TC().view().cede]).toEqual(['JAP', 'June 1944', 3, true, true]);
    says('history stop 3');
    says('Japan, June 1944');
  });

  it('the room names the Soviet Union\'s price first, with its button and its tip', () => {
    load();
    expect(page().title).toBe('PEACE TALKS');
    expect(page().headline).toBe('Nobody you are fighting signs as things stand, but 10 of them would for a price.');
    says(`headed "${page().headline}"`);
    const rows = block('AT WAR WITH YOU'), sov = rows[0];
    expect(sov.title).toBe('The Soviet Union');
    expect(sov.lines.slice(-4)).toEqual(['The Soviet Union will not sign as things stand.', 'It would sign today at a price: you give up Seoul, Pusan, Pyongyang and 2 more; it keeps Dairen, Karafuto, Chongjin and 3 more, which it holds.', 'Supplies: 89 in 100 of what your country needs comes in today, and 70 in 100 after it.', 'Your name: Germany and Thailand fight on against the Soviet Union, and will remember that you made your own peace.']);
    expect(sov.tones.slice(-3)).toEqual(['amber', 'amber', 'amber']);
    says(`Its last four lines read "${sov.lines.at(-4)}" and, in amber, "${sov.lines.at(-3)}", "${sov.lines.at(-2)}" and "${sov.lines.at(-1)}"`);
    expect(sov.buttons.map((b) => [b.label, !!b.danger])).toEqual([['ASK FOR PEACE', false], ['PAY THE PRICE', true]]);
    says('two buttons: ASK FOR PEACE, and in red PAY THE PRICE');
    says(`its tip reads "${sov.buttons[1].tip}"`);
    // (the picture steps press the first button of a name: it must be the Soviet Union's)
    expect(rows.flatMap((r) => r.buttons).find((b) => b.label === 'PAY THE PRICE')!.act).toBe('parley:price:SOV');
    expect(rows.filter((r) => r.buttons[1]?.label === 'MAKE PEACE').map((r) => r.title)).toEqual(['France', 'Belgium', 'Luxembourg', 'Denmark', 'Nepal']);
    says('France, Belgium, Luxembourg, Denmark and Nepal ask for no ground, and their second button is MAKE PEACE');
  });

  it('the price is paid, the ground changes hands that day, and a month later the truce has run a month', () => {
    load();
    expect(orders).toContain('press\tPAY THE PRICE\tdoes');
    const did = TC().act('parley:price:SOV') as { ok: boolean; note: string };
    expect(did).toMatchObject({ ok: true, note: 'Japan buys peace from the Soviet Union: it gives up Dairen, Seoul, Karafuto and 8 more.' });
    says(`The note says "${did.note}"`);
    expect(page().headline).toBe('Nobody you are fighting signs as things stand, but 9 of them would for a price.');
    says(`"${page().headline}"`);
    expect(block('AT WAR WITH YOU').map((r) => r.nat)).not.toContain('SOV');
    expect(block('TRUCES').map((r) => r.lines)).toEqual([['Truce with the Soviet Union: 24 of 24 months left. Its staff makes no war on you while it lasts. Declaring war on it ends the truce.']]);
    says(`under TRUCES: "${block('TRUCES')[0].lines[0]}"`);
    const g = game(), at = (name: string): number => g.regions.findIndex((r) => r.name === name);
    expect(['Seoul', 'Pyongyang', 'Pusan', 'Kwangju', 'Kangnung', 'Dairen', 'Taihoku', 'Formosa'].map((n) => g.regions[at(n)].owner)).toEqual(['SOV', 'SOV', 'SOV', 'SOV', 'SOV', 'SOV', 'JAP', 'JAP']);
    says('all of Korea wear the Soviet Union\'s color, Formosa stays Japan\'s');
    const theirs = new Set(g.regions.filter((r) => r.owner === 'SOV').map((r) => r.id));
    expect(g.corps.filter((c) => c.nat === 'JAP' && !c.dead && theirs.has(c.reg)).map((c) => c.name)).toEqual([]);
    expect(g.airFleets.filter((f) => f.nat === 'JAP' && theirs.has(f.base)).map((f) => f.name)).toEqual([]);
    says('no Japanese army or aircraft stands on that ground');
    expect(TC().view().round.bright).toBe(19);
    says('19 armies still have moves left: the first press shows the nudge');
    expect(orders.filter((l) => l.startsWith('end-month'))).toEqual(['end-month', 'end-month\t\tdoes']);
    const e = TC().endMonth() as { month?: { lead?: { headline?: string }; score?: { label: string; sub: string }[] } };
    expect([TC().view().date, e.month?.lead?.headline]).toEqual(['July 1944', 'Peace between Japan and the Soviet Union']);
    says('July 1944, and the month\'s card, which leads "Peace between Japan and the Soviet Union"');
    // (Ground given for the peace was not lost at a front: five provinces of Korea are in no count, parley.ts cededNotLost.)
    expect(e.month?.score?.find((x) => x.label === 'PROVINCES')?.sub).toBe('none won · 2 lost');
    says('its count of provinces reads "none won · 2 lost"');
    expect(block('TRUCES')[0].lines[0]).toContain('23 of 24 months left');
    says('the truce now has "23 of 24 months left"');
  });

  it('the switch stands on OPTIONS, THIS WAR under the name the steps give it', () => {
    expect(read(`${SRC}Campaign/CampaignPlayerController.cpp`)).toContain('Add(TEXT("cederule"), TEXT("Peace at a price"),');
    expect(read(`${SRC}Campaign/CampaignOptionShelves.h`)).toContain('{ TEXT("cederule"), TEXT("war") }');
    expect(read(`${SRC}Campaign/CampaignOptionShelves.h`)).toContain('{ TEXT("war"), TEXT("THIS WAR"),');
    says('the switch "Peace at a price" reads ON');
  });
});
