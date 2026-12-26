// Every page of the 3D game's campaign, opened as the installed game opens it (the ship list's rules on), with a watch
// kept on the look at the war (speed, 26 December 2026; src/campaign/look.ts): each thing the look hands out a second
// time is worked out afresh beside it, and has to be the same. It guards what a later change can break without a wrong
// word on the first page tried: a reading that changes the war for the moment of asking (what would the lanes bring with
// this fleet in harbour?) and forgets to ask inside `whatIf` is given the answer of the war as it stands. The Pacific's
// OIL page did so on the first tree this was tried on, in one war of sixteen.
import { vi } from 'vitest';
// (two of the saves are of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { existsSync, readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { afterAll, beforeAll, describe, expect, it } from 'vitest';
import { watchLooks } from '../src/campaign/look';
import type { StaffEye } from '../src/campaign/staffknows';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Any = Record<string, (...a: unknown[]) => any>;
const TC = (): Any => (globalThis as unknown as { TC: Any }).TC;
const ROOT = '../unreal/TheaterCommand/';
const read = (path: string): string => readFileSync(new URL(ROOT + path, import.meta.url), 'utf8') as string;
const SHIP: string[] = [];
for (const m of read('Source/TheaterCommand/Release2Ship.cpp').matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const flags = globalThis as { TC_HOME_FRONT?: unknown; TC_BUILD_DOOR?: unknown; TC_HOLD_ORDER?: unknown };

const told = (v: unknown): string => JSON.stringify(v, (_k, x) => (x instanceof Map || x instanceof Set ? [...x] : typeof x === 'number' && !Number.isFinite(x) ? `${x}` : ArrayBuffer.isView(x) ? [...(x as Uint8Array)] : x)) ?? 'nothing';
const stale = new Map<string, string>(), asked = new Map<string, number>();
let page = '', looked = 0;
beforeAll(() => {
  flags.TC_HOME_FRONT = 1; flags.TC_BUILD_DOOR = 1; flags.TC_HOLD_ORDER = 1;
  watchLooks((name, kept, work) => {
    // (The sea reading is a drawer of its own and holds what its asker puts there; the flags' names leave out the chart's own sightings.)
    if (name === 'sea') return;
    // (What is asked thousands of times over, a province's yield and plots, is looked at again every so often; the rest each time.)
    const kind = name.split(':')[0], n = (asked.get(kind) ?? 0) + 1;
    asked.set(kind, n);
    if (n > 400 && n % 61 !== 0) return;
    looked++;
    // (A staff's eye works out what is asked of it as it goes, from what it sees and the report books it reads: those are looked at.)
    const bare = (v: unknown): unknown => (name === 'flags' ? (v as string[]).filter((k) => !k.startsWith('sight:'))
      : name.startsWith('staff eye') ? [(v as StaffEye).sight, (v as StaffEye).q, (v as StaffEye).books] : v);
    const was = told(bare(kept)), is = told(bare(work()));
    if (was !== is && !stale.has(kind)) stale.set(kind, `${name}, kept on ${page}: ${was.slice(0, 200)} and is now ${is.slice(0, 200)}`);
  });
});
afterAll(() => { watchLooks(null); delete flags.TC_HOME_FRONT; delete flags.TC_BUILD_DOOR; delete flags.TC_HOLD_ORDER; });

const PAGES = ['repairs', 'lorries', 'atom', 'staff', 'cabinet', 'men', 'trade', 'towns', 'home', 'raids', 'crossings', 'forces', 'spies', 'goals', 'moves', 'oil', 'supplies', 'occupied', 'weather', 'abroad', 'reports', 'airreports', 'south', 'peace', 'builddoor', 'airfield', 'bread', 'heroes', 'table:meet'];
const ASKS = ['needsYou', 'ledger', 'diplomacy', 'research', 'offers', 'homeFront', 'bargainsLook', 'generals', 'openingCard', 'roll'];
// (The third war came with the Pacific's work of 25 December: it is the one whose OIL page prices each fleet at sea.)
const at = (f: string): URL => new URL(`${ROOT}Tools/pacific_run/saves/${f}.json.gz`, import.meta.url);
const WARS: [string, () => string][] = ['usa-1942-03-landings-on', 'jap-1941-02-china-offers-peace', 'jap-1943-04-oil-is-short'].filter((f) => existsSync(at(f)))
  .map((f) => [f, () => gunzipSync(readFileSync(at(f))).toString() as string]);

describe.each(WARS)('the pages of %s', (_name, text) => {
  it('are drawn from what each part would find by itself', () => {
    asked.clear(); stale.clear(); looked = 0; page = 'the loading';
    expect(TC().load(text())).toBeTruthy();
    page = 'the ship list'; TC().r2Ship(SHIP);
    page = 'the picture';
    const v = TC().view(), me = v.human as string;
    for (const id of new Set<string>([...PAGES, ...((v.pages ?? []) as { id: string }[]).map((p) => p.id)])) { page = `page ${id}`; TC().page(id, -1); }
    for (const f of ASKS) { page = f; TC()[f](); }
    const towns = ((v.glance ?? []) as { own: boolean; region: number }[]).filter((x) => x.own).slice(0, 5);
    for (const { region } of towns) for (const f of ['buildBoard', 'raiseBoard', 'arsenal', 'province']) { page = `${f} ${region}`; TC()[f](region); }
    for (const f of (v.fleets as { id: number; nat: string }[]).filter((x) => x.nat === me).slice(0, 8)) { page = `fleet ${f.id}`; TC().fleetInHand(f.id); TC().force('fleet', f.id); TC().page(`fleet:${f.id}`, -1); }
    expect([...stale.values()]).toEqual([]);
    expect(looked).toBeGreaterThan(3000);
  }, 180_000);
});
