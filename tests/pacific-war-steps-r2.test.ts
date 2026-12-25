// The Mac's picture steps of the three rules for the war in the Pacific (Tools/pacific_run/pacific-war.steps.txt): what
// that file tells the Mac's reader to look for is asked of the rules here, on the saved game that lies gzipped beside
// it, loaded as the 3D game loads it (the ship list's ON rows), so that a change of words, or a rules change that moves
// the scene, is seen here before a Mac run is read against a stale file.
import { vi } from 'vitest';
// (the save is of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { fleetFrontOn } from '../src/campaign/fleetfront';
import { stopOf } from '../src/campaign/history';
import { isleGuardOn } from '../src/campaign/isleguard';
import { isleKeepOn } from '../src/campaign/islekeep';
import { nextWarOn } from '../src/campaign/nextwar';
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
const steps = read(`${DIR}pacific-war.steps.txt`);
const orders = steps.split('\n').filter((l) => l && !l.startsWith('#'));
const plain = (t: string): string => t.replace(/\s+/g, ' ');
const notes = plain(steps.split('\n').filter((l) => l.startsWith('#')).map((l) => l.slice(1).trim()).join(' '));
const says = (sentence: string): void => { expect(notes).toContain(plain(sentence)); };
const SHIP: string[] = [];
for (const m of read(`${SRC}Release2Ship.cpp`).matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const NAME = 'usa-1943-09-fleet-front';
function load(): void {
  TC().load(gunzipSync(readFileSync(new URL(`${DIR}saves/${NAME}.json.gz`, import.meta.url))).toString());
  TC().r2Ship(SHIP);
}
const game = () => loadGame(TC().save().text)!;
const CALIFORNIA = ['Santa Barbara', 'San Diego', 'San Francisco', 'Los Angeles', 'Monterey', 'Seattle'];

describe('the picture steps of the three Pacific rules say what the rules give', () => {
  it('loads its one saved game as written, with the three switches on in the save and in the ship list', () => {
    expect(orders.filter((l) => /^(start|load)\t/.test(l))).toEqual([`load\t${NAME}.json\tdoes`]);
    expect(orders).toHaveLength(14);
    says('ONE launch, 14 steps');
    expect(SHIP).toEqual(expect.arrayContaining(['isleguardrule', 'nextwarrule', 'fleetfrontrule', 'islekeeprule']));
    says('ON in the ship list since the owner\'s pick of 25 December 2026');
    says('islekeep ("Taken islands keep a guard"), ON in the ship list by the owner\'s second pick of 25 December 2026');
    load();
    const g = game();
    expect([g.human, TC().view().date, stopOf(g), isleGuardOn(g), nextWarOn(g), fleetFrontOn(g)]).toEqual(['USA', 'September 1943', 3, true, true, true]);
    // (the fourth switch is not in the save: the ship list alone turns it on, as the launch word does on the Mac)
    expect(isleKeepOn(g)).toBe(true);
    expect(isleKeepOn(loadGame(gunzipSync(readFileSync(new URL(`${DIR}saves/${NAME}.json.gz`, import.meta.url))).toString())!)).toBe(false);
    says('The saved game was made before it and does not carry its switch');
    says('history stop 3, seed 6');
    says('America, September 1943');
    const list = (TC().view().todo as { t: string }[]).map((r) => r.t);
    expect(list[0]).toBe('A CORPS HAS NO SUPPLIES');
    says(`leads "${list[0]}"`);
  });

  it('America\'s battle fleet and its carriers lie at Saipan, and the fleet\'s page counts its ships', () => {
    load();
    const mine = (TC().view().fleets as { id: number; nat: string; name: string; port: string; bb: number; ca: number; dd: number }[]).filter((f) => f.nat === 'USA');
    const line = mine.find((f) => f.name === 'Pacific Fleet')!;
    expect([line.id, line.port, line.bb, line.ca, line.dd]).toEqual([39, 'Saipan', 15, 21, 116]);
    expect(mine.find((f) => f.name === 'Pacific Carrier Fleet')!.port).toBe('Saipan');
    says('the Pacific Fleet and the Pacific Carrier Fleet are based at Saipan');
    says('15 battleships, 21 cruisers and 116 destroyers');
    const page = TC().page('fleet:39') as { title: string; headline: string };
    says(`${page.title}, "${page.headline}"`);
    expect(orders.filter((l) => l === 'open-page\tfleet:39')).toHaveLength(2);
  });

  it('a month later the fleet still has a base at the front', () => {
    load();
    expect(TC().view().round.bright).toBeGreaterThan(0);
    says('the first press shows the nudge');
    expect(orders.filter((l) => l.startsWith('end-month'))).toEqual(['end-month', 'end-month\t\tdoes']);
    TC().endMonth();
    expect(TC().view().date).toBe('October 1943');
    says('October 1943');
    const line = (TC().view().fleets as { id: number; port: string }[]).find((f) => f.id === 39)!;
    expect(CALIFORNIA).not.toContain(line.port);
  });

  it('the four switches stand on OPTIONS, COMPUTER COUNTRIES under the names the steps give them', () => {
    const pc = read(`${SRC}Campaign/CampaignPlayerController.cpp`), shelves = read(`${SRC}Campaign/CampaignOptionShelves.h`);
    expect(shelves).toContain('{ TEXT("rivals"), TEXT("COMPUTER COUNTRIES"),');
    for (const [act, title] of [['isleguardrule', 'Island countries guard their home'], ['nextwarrule', 'Armies sail on to the next war'], ['fleetfrontrule', 'Fleets go back to the front'], ['islekeeprule', 'Taken islands keep a guard']]) {
      expect(pc).toContain(`Add(TEXT("${act}"), TEXT("${title}"),`);
      expect(shelves).toContain(`{ TEXT("${act}"), TEXT("rivals") }`);
      says(`"${title}"`);
    }
    says('all four ON');
  });
});
