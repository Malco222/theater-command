// The Mac's picture steps of Your own carriers wait for you (Tools/pacific_run/decks-wait.steps.txt): every sentence
// that file tells the Mac's reader to look for is asked of the rules here, on the saved game that lies gzipped beside
// it, loaded as the 3D game loads it (the ship list's ON rows, of which this rule is not one: the saved game carries
// its switch), so that a change of words, or a rules change that moves the scene, is seen here before a Mac run is
// read against a stale file.
import { vi } from 'vitest';
// (the save is of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { decksWaitOn } from '../src/campaign/deckswait';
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
const steps = read(`${DIR}decks-wait.steps.txt`);
const orders = steps.split('\n').filter((l) => l && !l.startsWith('#'));
const plain = (t: string): string => t.replace(/\s+/g, ' ');
const notes = plain(steps.split('\n').filter((l) => l.startsWith('#')).map((l) => l.slice(1).trim()).join(' '));
const says = (sentence: string): void => { expect(notes).toContain(plain(sentence)); };
const SHIP: string[] = [];
for (const m of read(`${SRC}Release2Ship.cpp`).matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const NAME = 'usa-1943-06-carriers-wait';
function load(): void {
  expect(orders).toContain(`load\t${NAME}.json\tdoes`);
  TC().load(gunzipSync(readFileSync(new URL(`${DIR}saves/${NAME}.json.gz`, import.meta.url))).toString());
  TC().r2Ship(SHIP);
}
const game = () => loadGame(TC().save().text)!;
interface Row { k: string; t: string; tip: string; tone?: number }
interface Entry { title: string; lines: string[]; buttons: { label: string; act: string }[] }
interface Page { title: string; headline: string; note: string; top: { label: string; act: string; ok: boolean }[]; sections: { heading: string; rows: Entry[] }[]; card?: Record<string, any> }
interface Month { month: { staff: { text: string }[]; rows: { place: string; tag: string; text: string; figures: { value: string; label: string }[] }[] } }
const list = (): Row[] => TC().view().todo as Row[];
const mine = (): Row | undefined => list().find((r) => /^YOUR CARRIERS CAN STRIKE/.test(r.t));
const kept = () => game().fleets.find((f) => f.nat === 'USA' && f.name === 'Pacific Carrier Fleet')!;
const late = 'Navy: flew the Pacific Carrier Fleet\'s aircraft at ships off Wake Island, as you had planned no strike for them this month';

describe('the picture steps of Your own carriers wait for you say what the rules give', () => {
  it('loads its one saved game as written, with the switch on in the save and off in the ship list', () => {
    expect(orders.filter((l) => /^(start|load)\t/.test(l))).toEqual([`load\t${NAME}.json\tdoes`]);
    expect(orders).toHaveLength(16);
    says('ONE launch, 16 steps');
    // (the row is off until the owner has answered: the scene must not lean on the ship list)
    expect(SHIP).not.toContain('deckswaitrule');
    says('OFF in the ship list until the owner answers');
    load();
    const g = game();
    expect([g.human, TC().view().date, stopOf(g), decksWaitOn(g), TC().view().deckswait]).toEqual(['USA', 'June 1943', 3, true, true]);
    says('game of America (history stop 3, played by hand from September 1939)');
    says('America, June 1943');
    const f = kept();
    expect([f.ships.cv, f.ordered, g.seas[f.zone].name]).toEqual([5, true, 'Wake Waters']);
    says('he keeps the Pacific Carrier Fleet (5 carriers, off Wake Island) under his own orders');
    // Nothing was flown from it as this month opened.
    expect(g.airFleets.find((w) => w.ship === f.id && w.kind === 'bmr')!.flew).not.toBe(g.turn);
    says('Nothing was flown from the Pacific Carrier Fleet as the month opened');
  });

  it('June: the amber row, its tip, and the page it opens', () => {
    load();
    const row = mine()!;
    expect([row.t, row.tone, row.k]).toEqual(['YOUR CARRIERS CAN STRIKE A FLEET', 1, `page:wings:${kept().id}`]);
    says('in amber: YOUR CARRIERS CAN STRIKE A FLEET');
    expect(row.tip).toBe('The 4th Fleet is off Wake Island, in reach of the Pacific Carrier Fleet. You keep that fleet under your own orders, so its aircraft wait for you: a press opens them, and PLAN A STRIKE shows the chance and the losses before you give the order. End the month without one and your admirals fly it for you.');
    says(`Its tip: "${row.tip}"`);
    expect(orders).toContain('press\tYOUR CARRIERS CAN STRIKE A FLEET');
    const p = TC().page(row.k.slice(5)) as Page;
    expect([p.title, p.headline, p.top.map((b) => b.label)]).toEqual(['THE AIRCRAFT OF THE PACIFIC CARRIER FLEET', '5 carriers: 385 of 390 aircraft aboard', ['PLAN A STRIKE']]);
    says('the page THE AIRCRAFT OF THE PACIFIC CARRIER FLEET, headed "5 carriers: 385 of 390 aircraft aboard", the button PLAN A STRIKE at its top');
    const wing = p.sections.flatMap((s) => s.rows).find((r) => r.title === 'Pacific Carrier Fleet strike wing')!;
    expect(wing.lines[0]).toBe('235 of 240 strike aircraft. Reaches 450 km. Readiness 100%.');
    expect(wing.lines[1].startsWith('Ranged on deck, ready for a strike.')).toBe(true);
    says('Its strike wing reads "235 of 240 strike aircraft. Reaches 450 km. Readiness 100%." and "Ranged on deck, ready for a strike."');
  });

  it('with no strike planned his admirals fly it as the month ends, and the month\'s card says so; in July he flies his own, and no such line follows', () => {
    load();
    expect(TC().view().round.bright).toBe(1);
    says('1 army at the front still has moves left: the first press shows the nudge');
    expect(orders.filter((l) => l.startsWith('end-month'))).toEqual(['end-month', 'end-month\t\tdoes', 'end-month', 'end-month\t\tdoes']);
    const e = TC().endMonth() as Month;
    expect(TC().view().date).toBe('July 1943');
    expect(e.month.staff.map((x) => x.text)).toContain(late);
    says(`July 1943, and the month's card says who flew it: among your staff's lines "${late}"`);
    const hit = e.month.rows.find((r) => r.place === 'The 4th Fleet')!;
    expect([hit.tag, hit.text, hit.figures.map((x) => `${x.value} ${x.label}`)]).toEqual(['HIT', '235 bombers struck the fleet at sea.', ['3 ships sunk']]);
    says('the entry "The 4th Fleet", marked HIT: "235 bombers struck the fleet at sea." with "3 ships sunk"');
    // July: the enemy fleet is still there, and the row is back.
    expect([mine()?.t, mine()?.tone]).toEqual(['YOUR CARRIERS CAN STRIKE A FLEET', 1]);
    says('the list again shows, in amber, YOUR CARRIERS CAN STRIKE A FLEET');
    const g = game(), f = kept(), wing = g.airFleets.find((w) => w.ship === f.id && w.kind === 'bmr')!, foe = g.fleets.find((x) => x.nat === 'JAP' && x.name === '4th Fleet')!;
    const id = `plan:fleet:${foe.id}:${wing.id}`;
    expect(orders).toContain(`open-page\t${id}\tcard FLEET STRIKE: THE 4TH FLEET`);
    const p = TC().page(id) as Page, c = p.card!;
    expect([p.title, c.verdict, c.what, c.fly.label, c.fly.ok, c.fly.act]).toEqual(['FLEET STRIKE: THE 4TH FLEET', 'Very likely to succeed', '2 cruisers, 3 destroyers and 7 submarines', 'FLY THE RAID', true, `raid:fleet:${foe.id}:${wing.id}`]);
    says('FLEET STRIKE: THE 4TH FLEET, "Very likely to succeed", against "2 cruisers, 3 destroyers and 7 submarines"');
    expect(c.effects).toBe('About 4.4 bombs and torpedoes should hit. That should sink 1 destroyer, with a chance of 70% for a cruiser. Carriers and battleships are aimed at first, and every ship hit leaves the fleet less fit for sea.');
    says(`It reads "${c.effects}" The button FLY THE RAID`);
    expect(orders).toContain('press\tFLY THE RAID\tdoes');
    const did = TC().act(c.fly.act) as { ok: boolean; note: string; open: string };
    expect([did.ok, did.note, /^airreport:\d+$/.test(did.open)]).toEqual([true, 'One destroyer of the 4th Fleet is sunk.', true]);
    const rep = TC().page(did.open) as Page;
    expect([plain(rep.title), rep.headline, rep.note]).toEqual(['THE RAID REPORT · WATERS OFF WAKE ISLAND', 'Air strike on the 4th Fleet: unopposed', 'July 1943. One destroyer of the 4th Fleet is sunk. The raid lost 6 aircraft. No fighters came up.']);
    says('the report opens: THE RAID REPORT · WATERS OFF WAKE ISLAND, headed "Air strike on the 4th Fleet: unopposed". It reads "July 1943. One destroyer of the 4th Fleet is sunk. The raid lost 6 aircraft. No fighters came up."');
    expect(mine()).toBeUndefined();
    says('The row of the carriers is gone from the chief\'s list: the strike is planned and flown');
    expect(TC().view().round.bright).toBe(2);
    says('2 armies at the front still have moves left: the first press shows the nudge');
    const n = TC().endMonth() as Month;
    expect(TC().view().date).toBe('August 1943');
    expect(n.month.staff.some((x) => /Pacific Carrier Fleet/.test(x.text))).toBe(false);
    says('August 1943, and no line of your staff says the admirals flew the Pacific Carrier Fleet\'s aircraft: the strike was his own');
    // August: only shipping is in reach, which is there every month: a standing job lower in the list, not amber.
    const row = mine()!, at = list().indexOf(row);
    expect([row.t, row.tone]).toEqual(['YOUR CARRIERS CAN STRIKE SHIPPING', undefined]);
    expect(list().slice(0, at).every((r) => !r.tone || r.tone > 0)).toBe(true);
    expect(list().some((r) => r.tone === 1)).toBe(false);
    expect(row.tip.startsWith('The enemy\'s shipping crosses the waters off the Marshalls, in reach of the Pacific Carrier Fleet.')).toBe(true);
    says('no longer amber: YOUR CARRIERS CAN STRIKE SHIPPING. Its tip begins "The enemy\'s shipping crosses the waters off the Marshalls, in reach of the Pacific Carrier Fleet."');
  }, 600000);

  it('the Options steps open the shelf the switch stands on', () => {
    expect(orders.slice(-4)).toEqual(['press\tMENU', 'press\tOPTIONS', 'press\tTHE SEA', 'press\tBACK TO THE WAR']);
    expect(read(`${SRC}Campaign/CampaignPlayerController.cpp`)).toContain('Add(TEXT("deckswaitrule"), TEXT("Your own carriers wait for you")');
    expect(read(`${SRC}Campaign/CampaignOptionShelves.h`)).toContain('{ TEXT("deckswaitrule"), TEXT("sea") }');
    expect(read(`${SRC}Campaign/CampaignOptionShelves.h`)).toContain('{ TEXT("sea"), TEXT("THE SEA")');
    says('the switch "Your own carriers wait for you" reads ON');
  });
});
