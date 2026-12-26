// The list speaks of the landing he has planned (release 2, row wayover; Rules/moves-way.ts landingRow). The playtest of
// 26 December 2026: America made Koryak to Niigata its plan in July 1945. By November three corps stood on the quay, nobody
// was seen on the beach, and in nine months the chief's list never spoke of it. Asked on the saved game of July 1944.
import { vi } from 'vitest';
// (the save is of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { describe, expect, it } from 'vitest';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';
import { standing, waysOver } from '../src/campaign/wayover';
import { landingRow } from '../unreal/TheaterCommand/Rules/moves-way';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

const TC = (globalThis as unknown as { TC: Record<string, (...a: unknown[]) => any> }).TC;
const TEXT = gunzipSync(readFileSync(new URL('../unreal/TheaterCommand/Tools/pacific_run/saves/usa-1944-07-no-way-to-japan.json.gz', import.meta.url))).toString();
interface Row { k: string; t: string; tip: string }
const list = (): Row[] => TC.view().todo;
const ours = (): Row | undefined => list().find((r) => /LANDING (?:AT|IS|WAITS)/.test(r.t));
/** The war with the crossing named as his plan, and that many of its corps set down on the quay. */
function planned(there: number): Game {
  TC.load(TEXT);
  const act = TC.page('moves').sections.flatMap((s: any) => s.rows).flatMap((r: any) => r.buttons).find((b: any) => b.label === 'MAKE THIS THE PLAN').act;
  TC.act(act, -1);
  const g = loadGame(TC.save().text)!, w = waysOver(g).find((x) => x.planned)!;
  for (const x of w.force.slice(0, there)) {
    const from = g.regions[x.c.reg];
    from.units = from.units.filter((u) => u !== x.c);
    for (const k of Object.keys(g.flags)) if (k.startsWith('march') && k.endsWith(`:${x.c.id}`)) delete g.flags[k];
    x.c.reg = w.quay;
    g.regions[w.quay].units.push(x.c);
  }
  return g;
}
/** The row as the month's advice reads with this in it (the reading is kept for the month, so it is set there). */
function rowWith(g: Game, change: Partial<ReturnType<typeof waysOver>[number]>): ReturnType<typeof landingRow> {
  Object.assign(waysOver(g).find((x) => x.planned)!, { barred: null, bar: null, risk: 0, clear: true, seen: true, foes: 0, weight: 0, chance: 1, after: 'holds' }, change);
  return landingRow(g, true);
}

describe('the landing he has planned, on the chief\'s list', () => {
  it('says nothing without a plan, and nothing while the first corps are still on their way', () => {
    TC.load(TEXT);
    expect(ours()).toBeUndefined();
    const g = planned(0);
    expect(standing(g, waysOver(g).find((x) => x.planned)!).there, 'one corps can sail at once').toHaveLength(1);
    expect(landingRow(g, true)).toBeNull();
    expect(rowWith(planned(2), {})).toBeNull();
  });

  it('leads with the landing once it can sail, from three corps on, and a press takes the army on the quay in hand', () => {
    const g = planned(3), w = waysOver(g).find((x) => x.planned)!, row = rowWith(g, {})!;
    expect(row).toMatchObject({ k: `siege:${w.quay}`, t: 'THE LANDING AT KUSHIRO IS READY', first: true });
    expect(row.t.length).toBeLessThanOrEqual(34);
    expect(row.tip).toMatch(/^Three corps stand at Honolulu for your landing at Kushiro, and two corps more are on the way\. The crossing is open and safe today\. You can see nobody at Kushiro\. /);
    expect(row.tip).toContain('The order to sail is yours.');
    expect(landingRow(g, false), 'not in another country\'s month').toBeNull();
  });

  it('names what holds it up: the sky, the sea, or an enemy too strong for it', () => {
    const g = planned(5);
    expect(rowWith(g, { barred: 'sky', bar: 'Japanese fighters hold the sky over Kushiro.' })).toMatchObject({ k: 'page:moves', t: 'YOUR LANDING WAITS FOR THE SKY' });
    expect(rowWith(g, { barred: 'sky', bar: 'Japanese fighters hold the sky over Kushiro.' })!.tip).toMatch(/^Five corps stand at Honolulu for your landing at Kushiro\. Japanese fighters hold the sky over Kushiro\./);
    expect(rowWith(g, { barred: 'sea', bar: 'The sea is closed.' })!.t).toBe('YOUR LANDING WAITS FOR THE SEA');
    expect(rowWith(g, { risk: 0.6, clear: false })!.t).toBe('YOUR LANDING WAITS FOR THE SEA');
    expect(rowWith(g, { foes: 4, weight: 12, chance: 0.2, after: null })!.t).toBe('YOUR LANDING IS TOO WEAK');
  });

  it('names the way to the enemy itself on the row of an army far from the war, until it is his plan', () => {
    TC.load(TEXT);
    const far = (): Row | undefined => list().find((r) => r.t === 'YOUR ARMY IS FAR FROM THE WAR');
    expect(far()!.tip).toMatch(/Your staff sees a way to Japan itself: from Honolulu to Kushiro, six marches from Tokyo\. You cannot see yet who holds Kushiro\. Open MOVE THE ARMY: MAKE THIS THE PLAN gathers five corps there at one press\.$/);
    planned(0);
    expect(far()?.tip ?? '').not.toContain('MAKE THIS THE PLAN');
  });

  it('stands on the list itself, and leaves it when the plan is dropped', () => {
    const g = planned(5);
    TC.load(saveGame(g));
    const row = ours();
    expect(row, list().map((r) => r.t).join(' / ')).toBeDefined();
    TC.act('moves:way:drop', -1);
    expect(ours()).toBeUndefined();
  });
});
