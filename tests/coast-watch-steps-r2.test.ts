// The Mac's picture steps of The coast watch reports real sailings (Tools/pacific_run/coast-watch.steps.txt): every
// sentence that file tells the Mac's reader to look for is asked of the rules here, on the saved game that lies
// gzipped beside it, loaded as the 3D game loads it (the ship list's ON rows, of which this rule is not one: the saved
// game carries its switch), so that a change of words, or a rules change that moves the scene, is seen here before a
// Mac run is read against a stale file.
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
import { trueWatchOn } from '../src/campaign/truewatch';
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
const steps = read(`${DIR}coast-watch.steps.txt`);
const orders = steps.split('\n').filter((l) => l && !l.startsWith('#'));
const plain = (t: string): string => t.replace(/\s+/g, ' ');
const notes = plain(steps.split('\n').filter((l) => l.startsWith('#')).map((l) => l.slice(1).trim()).join(' '));
const says = (sentence: string): void => { expect(notes).toContain(plain(sentence)); };
const SHIP: string[] = [];
for (const m of read(`${SRC}Release2Ship.cpp`).matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const NAME = 'usa-1942-09-coast-watch';
function load(): void {
  expect(orders).toContain(`load\t${NAME}.json\tdoes`);
  TC().load(gunzipSync(readFileSync(new URL(`${DIR}saves/${NAME}.json.gz`, import.meta.url))).toString());
  TC().r2Ship(SHIP);
}
const game = () => loadGame(TC().save().text)!;
interface Row { k: string; t: string; tip: string; tone?: number }
interface Band { kind: string; title?: string; text: string; tip?: string; region?: number }
interface Ended { month?: { lead?: { headline?: string }; bands?: Band[] } }
const list = (): Row[] => TC().view().todo as Row[];
const red = (): Row | undefined => list().find((r) => / CAN LAND (AT|ON) /.test(r.t));
const nudge = (): string => String(TC().view().round.question ?? '');
const watch = (e: Ended): Band[] => (e.month?.bands ?? []).filter((b) => b.kind === 'WARNING' && b.title === 'Coast watch');
// (the band's line is the sentence's first part, its tip the sentence whole)
const whole = (b: Band): string => plain(b.tip ?? b.text);
const holder = (name: string): string => { const g = game(); return g.regions.find((r) => r.name === name)!.ctrl; };
const goes = (r: Row): string => game().regions[+r.k.split(':')[1]].name;

describe('the picture steps of The coast watch reports real sailings say what the rules give', () => {
  it('loads its one saved game as written, with the switch on in the save and in the ship list', () => {
    expect(orders.filter((l) => /^(start|load)\t/.test(l))).toEqual([`load\t${NAME}.json\tdoes`]);
    expect(orders).toHaveLength(15);
    says('ONE launch, 15 steps');
    // (the row ships ON since the owner's pick of 25 December 2026; the saved game has the switch on in itself too)
    expect(SHIP).toContain('truewatchrule');
    says('ON in the ship list since the owner\'s pick of 25 December 2026');
    load();
    const g = game();
    expect([g.human, TC().view().date, stopOf(g), trueWatchOn(g), TC().view().trueWatch]).toEqual(['USA', 'September 1942', 3, true, true]);
    says('history stop 3');
    says('America, September 1942');
    expect(red()).toBeUndefined();
    expect(list().some((r) => r.tone === 2)).toBe(false);
    expect([list()[0].t, list()[0].tone]).toEqual(['2 CORPS CUT OFF ON GUAM', 1]);
    says('The chief\'s list has no red row; its first is in amber, 2 CORPS CUT OFF ON GUAM');
  });

  it('three months with nothing ordered: a quiet month, the warning with its red row, and the row gone again with no landing made', () => {
    load();
    expect(orders.filter((l) => l.startsWith('end-month'))).toEqual(['end-month', 'end-month\t\tdoes', 'end-month', 'end-month\t\tdoes', 'end-month', 'end-month\t\tdoes']);
    // (Until 25 December 2026 this war went on to a landing on Adak from Tokyo. With the row isleguard on in the ship
    // list Japan's home army does not sail, and the months below are what the rules play now.)
    expect(SHIP).toContain('isleguardrule');
    says('with the row isleguard on, Japan\'s home army no longer sails');
    // ---- September ends: October 1942 ----
    expect(nudge()).toContain('1 army at the front still has moves left');
    says('1 army at the front still has moves left: the first press shows the nudge');
    let e = TC().endMonth() as Ended;
    expect([TC().view().date, e.month?.lead?.headline]).toEqual(['October 1942', 'Defeat in the Celebes Sea']);
    says('October 1942, and the month\'s card, which leads "Defeat in the Celebes Sea"');
    expect(watch(e)).toHaveLength(0);
    says('It has no Coast watch warning: no shipping is gathering yet');
    expect(red()).toBeUndefined();
    expect(list().some((r) => r.tone === 2)).toBe(false);
    says('---- October 1942: still quiet ---- 004: Esc. The chief\'s list has no red row');
    // ---- October ends: November 1942 ----
    expect(nudge()).toContain('2 armies still have moves left');
    says('2 armies still have moves left: the first press shows the nudge');
    e = TC().endMonth() as Ended;
    expect([TC().view().date, e.month?.lead?.headline]).toEqual(['November 1942', 'The Combined Fleet is struck from the air']);
    says('November 1942, and the card leads "The Combined Fleet is struck from the air"');
    let cards = watch(e);
    expect(cards).toHaveLength(1);
    expect(e.month!.bands![0]).toBe(cards[0]);
    expect(cards[0].text).toBe('The coast watch reports Japanese shipping gathering at Kuantan');
    says('Its first band is a WARNING titled Coast watch: "The coast watch reports Japanese shipping gathering at Kuantan"');
    const first = 'The coast watch reports Japanese shipping gathering at Kuantan, with troops on the quays: enough to carry one corps. Nothing bars their way to Palawan, and they can sail before you next give orders. Ships of yours on the crossing, fighters over Palawan or troops in it would hold them off: nobody holds it now.';
    expect(whole(cards[0])).toBe(first);
    says(`"${first}"`);
    let row = red()!;
    expect(list()[0]).toEqual(row);
    expect([row.t, row.tone, row.k.startsWith('goto:'), goes(row)]).toEqual(['THE ENEMY CAN LAND AT PALAWAN', 2, true, 'Palawan']);
    says('First in the chief\'s list, in red: THE ENEMY CAN LAND AT PALAWAN');
    const tip = 'Japanese troops at Kuantan can land on Palawan. Nothing bars the way as things stand. Close the crossing with a fleet, hold the sky over the shore, or strengthen its garrison, and it leaves this list. Click to go to Palawan.';
    expect(plain(row.tip)).toBe(tip);
    says(`"${tip}"`);
    expect(orders).toContain('press\tTHE ENEMY CAN LAND AT PALAWAN');
    says('the map goes to Palawan');
    expect(['Palawan', 'Adak', 'Kiska', 'Attu', 'Dutch Harbor'].map(holder)).toEqual(['USA', 'USA', 'USA', 'USA', 'USA']);
    // ---- November ends: December 1942 ----
    expect(nudge()).toContain('3 armies still have moves left');
    says('3 armies still have moves left: the first press shows the nudge');
    e = TC().endMonth() as Ended;
    expect([TC().view().date, e.month?.lead?.headline]).toEqual(['December 1942', 'The Pacific Carrier Fleet is struck from the air']);
    says('December 1942, and the card leads "The Pacific Carrier Fleet is struck from the air"');
    expect(watch(e)).toHaveLength(0);
    says('It has no Coast watch warning');
    // (the watch tells what can sail, not what will: the row leaves the list and nobody has landed)
    expect(red()).toBeUndefined();
    expect(list().some((r) => r.tone === 2)).toBe(false);
    expect(['Palawan', 'Adak', 'Kiska', 'Attu'].map(holder)).toEqual(['USA', 'USA', 'USA', 'USA']);
    says('The chief\'s list has no red row any more, and Palawan is still America\'s');
    says('in December the row has left the list again with no landing made');
    // (the switch is still on in the game as it stands at the Options steps)
    expect(TC().view().trueWatch).toBe(true);
  }, 900000);

  it('the Options steps open the shelf the switch stands on', () => {
    expect(orders.slice(-4)).toEqual(['press\tMENU', 'press\tOPTIONS', "press\tTHE MONTH'S END", 'press\tBACK TO THE WAR']);
    expect(read(`${SRC}Campaign/CampaignPlayerController.cpp`)).toContain('Add(TEXT("truewatchrule"), TEXT("The coast watch reports real sailings")');
    expect(read(`${SRC}Campaign/CampaignOptionShelves.h`)).toContain('{ TEXT("truewatchrule"), TEXT("month") }');
    expect(read(`${SRC}Campaign/CampaignOptionShelves.h`)).toContain(`{ TEXT("month"), TEXT("THE MONTH'S END")`);
    says('the switch "The coast watch reports real sailings" reads ON');
  });
});
