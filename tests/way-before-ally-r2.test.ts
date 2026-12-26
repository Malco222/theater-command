// The way to the enemy itself before an ally's front (moves-sea.ts seaWaitRow). The second night of whole campaigns, 26
// December 2026, find 10: a month after Japan had struck, 5 CORPS WAIT FOR SHIPS sent a player's America to Ryazan. Where
// no fight of his own wants the corps and his staff sees a crossing to a great enemy, the list names that crossing, and the
// ally's front after it; once the crossing is his plan, or with the rule off, the row is what it was.
import { vi } from 'vitest';
// (the save is of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { beforeAll, describe, expect, it } from 'vitest';
import { loadGame, saveGame } from '../src/campaign/save';
import { setWayOver } from '../src/campaign/wayoverrule';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

interface Btn { label: string; act: string; ok: boolean }
interface Page { sections: { heading: string; rows: { title: string; buttons: Btn[] }[] }[] }
const TC = (globalThis as unknown as { TC: { load(text: string): unknown; r2Ship(acts: string[]): unknown; page(id: string): Page; act(a: string): { ok: boolean; note: string }; view(): { todo: { k: string; t: string; tip: string }[] } } }).TC;
const row = () => TC.view().todo.find((r) => /WAIT FOR SHIPS$|FAR FROM THE WAR$/.test(r.t));
let text = '';
beforeAll(() => { text = gunzipSync(readFileSync(new URL('../unreal/TheaterCommand/Tools/pacific_run/saves/usa-1942-03-no-front-of-its-own.json.gz', import.meta.url))).toString(); }, 60000);

describe('an army with no fight of its own to go to', () => {
  it('reads of the ways to Germany and to Japan first, and of the Soviet front after them', () => {
    TC.load(text); TC.r2Ship(['wayoverrule:on']);
    const r = row()!;
    expect([r.k, r.t]).toEqual(['page:moves', '5 CORPS WAIT FOR SHIPS']);
    // (Since the way overseas knows harbours, France has a beach of its own in it; the crossing to Japan is the safe one, and is named with it.)
    expect(r.tip).toMatch(/^No fight of your own is short of the corps at .+\. Your staff sees a way to Germany itself: from .+ from Berlin\. .*Open MOVE THE ARMY: .+ at one press\. A safer one leads to Japan: from Dutch Harbor to Tokyo\. Or your ships could take 5 corps to the front of the Soviet Union, first of all to Ryazan and Stalino: each place there has a button of its own\.$/);
    // (What the row says stands on the page it opens.)
    const s = TC.page('moves').sections, way = s.find((x) => x.heading === 'THE WAY TO JAPAN')!;
    expect(way.rows[0].title).toBe('Dutch Harbor to Tokyo');
    expect(s.find((x) => x.heading === 'SEND THEM BY SEA')!.rows.map((x) => x.title)).toEqual([expect.stringMatching(/^Ryazan/), expect.stringMatching(/^Stalino/)]);
    // Once the crossing is his plan, the way is not offered again.
    expect(TC.act(way.rows[0].buttons.find((b) => b.label === 'MAKE THIS THE PLAN')!.act).ok).toBe(true);
    expect(row()?.tip ?? '').not.toMatch(/Your staff sees a way/);
  }, 120000);
  it('with the rule for the way over off, the row is the ships\' own', () => {
    const g = loadGame(text)!; setWayOver(g, false); TC.load(saveGame(g));
    expect(row()).toMatchObject({ k: 'page:moves', t: '5 CORPS WAIT FOR SHIPS' });
    expect(row()!.tip).toMatch(/^No road leads from .+ to the front, and no fight of your own is short of them\. .+ first of all to Ryazan and Stalino\. /);
  }, 120000);
});
