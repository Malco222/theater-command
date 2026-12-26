// A siege that does not shut its town in, and the press that closes the ring (moves-ring.ts, a section of MOVE THE ARMY).
// The night of 26 December 2026, Japan played by the list and its presses: one division at Chungking's gates from October
// 1940 to January 1943, the row said "starve it out", and the town's stores never ran down. Here, on that war of September
// 1941: the row says so, the page names who can go, one press sends them, the ring closes and hunger does its work.
import { vi } from 'vitest';
// (the save is of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { beforeAll, describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { openRings, storesWords } from '../unreal/TheaterCommand/Rules/moves-ring';
import { ensureSupply } from '../src/campaign/game';
import { quietRowClass } from '../src/campaign/quiet';
import { loadGame, saveGame } from '../src/campaign/save';
import { siegeView } from '../src/campaign/siege';
import type { Game } from '../src/campaign/types';

interface Btn { label: string; act: string; ok: boolean; tip: string }
interface Page { headline: string; sections: { heading: string; text: string; rows: { title: string; lines: string[]; buttons: Btn[] }[] }[] }
const TC = (globalThis as unknown as { TC: { load(text: string): unknown; save(): { text: string }; page(id: string): Page; act(a: string): { ok: boolean; note: string }; view(): { todo: { k: string; t: string; tip: string }[] }; endMonth(): unknown } }).TC;
const CHUNGKING = 1051;
const row = () => TC.view().todo.find((r) => /CHUNGKING/.test(r.t) && /SHUT IN|BESIEGE/.test(r.t));
const game = (): Game => { const g = loadGame(TC.save().text)!; ensureSupply(g); return g; };
const part = () => TC.page('moves').sections.find((x) => x.heading === 'CLOSE THE RING');
let text = '';
beforeAll(() => { text = gunzipSync(readFileSync(new URL('../unreal/TheaterCommand/Tools/pacific_run/saves/jap-1941-09-chungking-not-shut-in.json.gz', import.meta.url))).toString(); }, 60000);

describe('a siege that does not bite', () => {
  it('is named on the list, with what the ring lacks, and opens the page that has the press', () => {
    TC.load(text);
    const g = game(), v = siegeView(g, CHUNGKING)!, x = openRings(g);
    expect([v.by, v.closed, v.left, v.stores]).toEqual(['JAP', false, 3, 3]);
    expect(x.map((y) => y.at)).toEqual([CHUNGKING]);
    expect(x[0].have).toBeLessThan(x[0].need);
    const r = row()!;
    expect([r.k, r.t]).toEqual(['page:moves', 'CHUNGKING IS NOT SHUT IN']);
    expect(r.tip).toMatch(/its stores are not running down\. It takes the weight of [\d.]+ full divisions to shut Chungking in, and you have [\d.]+: troops next door count for half\. MOVE THE ARMY has a press that sends six corps and closes the ring this month\./);
    expect(quietRowClass({ k: r.k, t: r.t, tip: r.tip }).id).toBe('ring-open');
    const p = part()!;
    expect(p.rows[0].buttons[0]).toMatchObject({ label: 'CLOSE THE RING', act: `ring:shut:${CHUNGKING}`, ok: true });
    // (Nobody leaves a province beside the town with nobody in it, and nobody goes who holds taken ground or a coast.)
    const goes = new Set([...x[0].enter, ...x[0].come.map((b) => b.c)]);
    for (const c of x[0].enter) expect(g.regions[c.reg].nb).toContain(CHUNGKING);
    expect(goes.size).toBe(6);
  });
  it('is closed at one press, and the town falls to hunger or a storm within the year', () => {
    TC.load(text);
    const done = TC.act(part()!.rows[0].buttons[0].act);
    expect(done.ok, done.note).toBe(true);
    expect(done.note).toMatch(/^Two corps join the army round Chungking\. Four corps march up beside it, .+\. The ring closes this month\.$/);
    expect(siegeView(game(), CHUNGKING)!.closed).toBe(true);
    expect(part()).toBeUndefined();
    expect(row()!.t).toBe('YOU BESIEGE CHUNGKING');
    expect(row()!.tip).toContain('It is shut in, and its stores last three more months.');
    let months = 0;
    while (months < 9 && game().regions[CHUNGKING].ctrl === 'CHN') { TC.endMonth(); months++; }
    expect(game().regions[CHUNGKING].ctrl).toBe('JAP');
  }, 200000);
  it('is closed by itself where the corps in the rear go up every month', () => {
    const g = loadGame(text)!;
    g.flags['sendk:JAP'] = 1;
    TC.load(saveGame(g));
    TC.endMonth();
    // (The corps in the rear come first by months: a second month may be needed.)
    if (!siegeView(game(), CHUNGKING)!.closed) TC.endMonth();
    expect(siegeView(game(), CHUNGKING)!.closed).toBe(true);
  }, 120000);
  it('says how a siege that bites stands', () => {
    expect(storesWords({ closed: true, left: 1, inside: 2, bySea: false })).toBe('It is shut in, and its stores last one more month. ');
    expect(storesWords({ closed: true, left: 0, inside: 2, bySea: false })).toBe('Its stores are gone, and the garrison is starving. ');
    expect(storesWords({ closed: true, left: 2, inside: 0, bySea: true })).toBe('Ships still bring it food, and it cannot be starved while they do. ');
    expect(storesWords({ closed: false, left: 2, inside: 0, bySea: false })).toBe('');
    // (Sixteen months over Oslo the row said that it could not be starved, and to starve it out: the town's own card names the sea to close.)
    const lines = ['Its own guard.', 'Ships still reach the harbour by the Skagerrak: the town cannot be starved while they do. A fleet at sea there, strong enough to close that water to them, starts its stores running down.'];
    expect(storesWords({ closed: true, left: 2, inside: 0, bySea: true, lines })).toBe(`${lines[1]} `);
    expect(storesWords({ closed: true, left: 2, inside: 0, bySea: true, lines }, true)).toBe(`${lines[1]} You have no fleet to do that, so only a storm takes it. `);
  });
});
