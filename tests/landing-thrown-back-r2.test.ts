// Canada's landing in Jutland, May 1941, on its own saved game (the second night of whole campaigns, 26 December 2026):
// three corps in the West Country for a landing his staff expects to be thrown back, a list that said only "too weak", a
// page that offered LAND CORPS NOW without a word of it and had the one crossing twice, and AN ARMY ASHORE, which opened a
// page where nothing can be pressed for 24 months.
import { vi } from 'vitest';
// (the saves are of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { removeCorps } from '../src/campaign/game';
import { quietRowClass } from '../src/campaign/quiet';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';

interface Btn { label: string; act: string; ok: boolean; tip: string }
interface Page { headline: string; sections: { heading: string; text: string; rows: { title: string; lines: string[]; tones?: string[]; buttons: Btn[] }[] }[] }
interface Row { k: string; t: string; tip: string; tone?: number }
const TC = (globalThis as unknown as { TC: { load(text: string): unknown; save(): { text: string }; page(id: string): Page; act(a: string): { ok: boolean; note: string }; view(): { todo: Row[] } } }).TC;
const text = (name: string): string => gunzipSync(readFileSync(new URL(`../unreal/TheaterCommand/Tools/map_feel/${name}.save.json.gz`, import.meta.url))).toString();
const CANADA = text('whole-far-can-may1941');
const load = (from: string, change?: (g: Game) => void): Game => { const g = loadGame(from)!; change?.(g); TC.load(saveGame(g)); return loadGame(TC.save().text)!; };
const row = (t: RegExp): Row | undefined => TC.view().todo.find((r) => t.test(r.t));
const THROWN = 'You can see nobody in Jutland. This force would get ashore, and your staff expects it to be thrown back into the sea within three months. It would have two divisions there by then, and about 88 would be needed to stay.';

describe("Canada's landing in Jutland, May 1941", () => {
  it('stands on MOVE THE ARMY once, and not again as the way to Italy, with what his staff expects of it', () => {
    load(CANADA);
    const ways = TC.page('moves').sections.filter((s) => s.heading.startsWith('THE WAY TO '));
    expect(ways.map((s) => s.heading)).toEqual(['THE WAY TO GERMANY']);
    const [r] = ways[0].rows;
    expect(r.title).toMatch(/^the West Country to Jutland /);
    expect([r.lines[1], r.tones![1]]).toEqual([THROWN, 'amber']);
    expect(r.buttons.find((b) => /^LAND \d CORPS NOW$/.test(b.label))!.tip).toMatch(/ You can see nobody there today\. Your staff expects (it|them) to be thrown back into the sea within three months\.$/);
  });

  it('has its reason on the list, and what money can do for it', () => {
    load(CANADA);
    const tip = row(/^YOUR LANDING IS TOO WEAK$/)!.tip;
    // (Between the two, since the same night: that no other shore is better, and what would change it.)
    expect(tip.startsWith(`Three corps stand in the West Country for your landing in Jutland. ${THROWN} Your staff sees no better shore this month. What would change that: `)).toBe(true);
    expect(tip).toContain(' Your crossing to Jutland could use troopships (MOVE THE ARMY). ');
    // (With nothing in the treasury there is nothing it could use.)
    load(CANADA, (g) => { g.nations.CAN.pp = 0; });
    expect(row(/^YOUR LANDING IS TOO WEAK$/)!.tip).not.toContain('could use');
  });

  it('AN ARMY ASHORE opens the page that has a crossing to take, and stops a quiet run as before', () => {
    // (His force too weak for any landing: the row opens the goals, as it did.)
    load(CANADA);
    expect(TC.act('moves:way:drop').ok).toBe(true);
    const plain = row(/^OBJECTIVE: AN ARMY ASHORE$/)!;
    expect([plain.k, /Your staff sees a way/.test(plain.tip)]).toEqual(['page:goals', false]);
    // Germany's army and fleet gone, and his staff would take a crossing: one press on that page makes it the plan.
    load(CANADA, (g) => { for (const c of [...g.corps]) if (c.nat === 'GER') removeCorps(g, c); g.fleets = g.fleets.filter((f) => f.nat !== 'GER'); });
    expect(TC.act('moves:way:drop').ok).toBe(true);
    const r = row(/^OBJECTIVE: AN ARMY ASHORE$/)!;
    expect(r.k).toBe('page:moves');
    expect(r.tip).toMatch(/ Your staff sees a way to Germany itself: from .+ to .+ from Berlin\. .*Open MOVE THE ARMY: MAKE THIS THE PLAN gathers .+ there at one press\.$/);
    expect([plain, r].map((x) => quietRowClass(x).id)).toEqual(['step', 'step']);
    expect(TC.page('moves').sections.flatMap((s) => s.rows).flatMap((x) => x.buttons).some((b) => b.label === 'MAKE THIS THE PLAN' && b.ok)).toBe(true);
    // (While it is the plan the landing has its row, and nothing more is offered here.)
    expect(TC.act(TC.page('moves').sections.flatMap((s) => s.rows).flatMap((x) => x.buttons).find((b) => b.label === 'MAKE THIS THE PLAN')!.act).ok).toBe(true);
    expect(row(/^OBJECTIVE: AN ARMY ASHORE$/)?.k ?? 'page:goals').toBe('page:goals');
  });
});
