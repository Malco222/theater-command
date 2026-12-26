// One landing, one row of the chief's list (the campaign's seventh batch, 26 December 2026). America of December 1941 read
// OBJECTIVE: AN ARMY ASHORE, YOUR ARMY WAITS FOR A LANDING and NEXT AIM: A FOOTHOLD IN GASCONY, the first two with the same
// sentence of the staff and the same page; and America of August 1943, whose objective is an army ashore in France or
// beyond, was shown the way to Japan under it.
import { vi } from 'vitest';
// (the saves are of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import ship from '../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp?raw';
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { TRUEWATCH, watchFill } from '../src/campaign/truewatch';

interface Row { k: string; t: string; tip: string }
const TC = (globalThis as unknown as { TC: { load(text: string): unknown; r2Ship(acts: string[]): unknown; page(id: string): { sections: { heading: string }[] }; view(): { todo: Row[] } } }).TC;
// The switches the 3D game ships ON (Release2Ship.cpp), THE WAY TO an enemy overseas among them: set as a war is opened.
const SHIP: string[] = [];
for (const m of ship.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const load = (name: string): void => {
  TC.load(gunzipSync(readFileSync(new URL(`../unreal/TheaterCommand/Tools/${name}.json.gz`, import.meta.url))).toString());
  TC.r2Ship(SHIP);
};

describe('a landing on the list', () => {
  it('is one row where his objective, his waiting army and his next aim all ask for it', () => {
    load('pacific_run/saves/usa-1941-11-before-pearl-harbor');
    const todo = TC.view().todo, ashore = todo.filter((r) => /ASHORE|WAITS FOR A LANDING|FOOTHOLD/.test(r.t));
    expect(ashore.map((r) => [r.k, r.t])).toEqual([['page:moves', 'OBJECTIVE: AN ARMY ASHORE']]);
    expect(ashore[0].tip).toMatch(/ Your staff sees a way to .+ MAKE THIS THE PLAN gathers .+ there at one press\. Your next aim is ".+" \(the O key\)\.$/);
    // (the page of goals has the aim as before)
    expect(TC.page('goals').sections.some((s) => /^NEXT AIM /.test(s.heading))).toBe(true);
  });

  it('is shown on the coast his objective asks for', () => {
    load('map_feel/whole-far-usa-aug1943.save');
    const row = TC.view().todo.find((r) => /ASHORE/.test(r.t))!;
    expect(row.tip).toContain(' Your staff sees a way to Germany itself: from ');
    expect(row.tip).not.toContain('Japan');
    // (an aim that is no landing keeps its own row)
    expect(TC.view().todo.some((r) => /^NEXT AIM: BEAT ITALY$/.test(r.t))).toBe(true);
  });

  it('and the shores there was no room to name are said in a sentence', () => {
    expect(watchFill(TRUEWATCH.says.rowMore, { n: 2 })).toBe(' 2 more of your shores lie open too.');
    expect(TRUEWATCH.says.rowMoreOne).toBe(' One more of your shores lies open too.');
  });
});
