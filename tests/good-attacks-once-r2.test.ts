// Speed, 26 December 2026: the list of good attacks weighs each attack with several forces, and what is the same for all of
// them is kept while the picture is worked out (look.ts): the aircraft each side brings over the place (air.ts), the ground
// his side holds and the roads home without one province or another (leftempty.ts), and where a corps of each arm could be
// raised, which every card of a corps asks (economy.ts raiseSite). Here each of them is worked out afresh as it is handed out
// a second time, in wars with a long front, and has to be the same.
import { vi } from 'vitest';
// (the saves are of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { afterAll, beforeAll, describe, expect, it } from 'vitest';
import { watchLooks } from '../src/campaign/look';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Any = Record<string, (...a: unknown[]) => any>;
const TC = (): Any => (globalThis as unknown as { TC: Any }).TC;
const read = (path: string): Uint8Array => readFileSync(new URL(`../unreal/TheaterCommand/${path}`, import.meta.url));
const SHIP: string[] = [];
for (const m of new TextDecoder().decode(read('Source/TheaterCommand/Release2Ship.cpp')).matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);

const KEPT = ['air:over', 'air:close', 'left:field', 'left:roads', 'raise:site'];
const told = (v: unknown): string => JSON.stringify(v, (_k, x) => (ArrayBuffer.isView(x) ? [...(x as Uint8Array)] : x));
const again = new Map<string, number>(), stale: string[] = [];
beforeAll(() => {
  watchLooks((name, kept, work) => {
    const kind = KEPT.find((k) => name.startsWith(`${k}:`));
    if (!kind) return;
    again.set(kind, (again.get(kind) ?? 0) + 1);
    if (told(kept) !== told(work())) stale.push(name);
  });
});
afterAll(() => watchLooks(null));

describe('what the list of good attacks keeps', () => {
  it.each(['sov-1944-01-war-in-the-west', 'usa-1944-07-no-way-to-japan'])('is what asking afresh finds, in %s', (name) => {
    again.clear(); stale.length = 0;
    expect(TC().load(gunzipSync(read(`Tools/pacific_run/saves/${name}.json.gz`)).toString())).toBeTruthy();
    TC().r2Ship(SHIP);
    const v = TC().view();
    // (Two corps set off in turn, and the picture after each.)
    const mine = (v.corps as { id: number; nat: string; ap: number; town?: unknown }[]).filter((c) => c.nat === v.human && c.ap > 0 && !c.town);
    let gone = 0;
    for (const c of mine) {
      if (gone >= 2) break;
      const to = (TC().reach([c.id]).regions as { id: number; attack?: unknown; war?: unknown; take?: unknown }[]).find((e) => !e.attack && !e.war && !e.take);
      if (to) { TC().move([c.id], to.id, 'the army', [c.id]); gone++; }
    }
    expect(gone).toBe(2);
    expect(stale).toEqual([]);
    expect(again.get('raise:site') ?? 0).toBeGreaterThan(20);
    if (v.human === 'SOV') for (const k of KEPT) expect(again.get(k) ?? 0, k).toBeGreaterThan(5);
  }, 120_000);
});
