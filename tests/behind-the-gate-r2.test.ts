// Turkey, September 1941, on its own saved game (the second night of whole campaigns, 26 December 2026): four German
// divisions in Thrace, a warning for Izmir alone, "no danger near" on MOVE THE ARMY, and Istanbul gone with Izmir in the
// same month, with a third of a division in it and no word.
import { vi } from 'vitest';
// (the saves are of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { arrivals, nextBehind } from '../src/campaign/arrived';
import { addCorps } from '../src/campaign/game';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';

interface Btn { label: string; act: string; ok: boolean; tip: string }
interface Page { headline: string; sections: { heading: string; text: string; rows: { title: string; lines: string[]; tones?: string[]; buttons: Btn[] }[] }[] }
interface Row { k: string; t: string; tip: string; tone?: number }
const TC = (globalThis as unknown as { TC: { load(text: string): unknown; save(): { text: string }; page(id: string): Page; view(): { todo: Row[] } } }).TC;
const text = (name: string): string => gunzipSync(readFileSync(new URL(`../unreal/TheaterCommand/Tools/map_feel/${name}.save.json.gz`, import.meta.url))).toString();
const TURKEY = text('whole-far-tur-sep1941');
const load = (from: string, change?: (g: Game) => void): Game => { const g = loadGame(from)!; change?.(g); TC.load(saveGame(g)); return loadGame(TC.save().text)!; };
const row = (t: RegExp): Row | undefined => TC.view().todo.find((r) => t.test(r.t));

describe('a stronger enemy beside Izmir, September 1941', () => {
  it('the row names Istanbul behind it, held by less than a division', () => {
    const g = load(TURKEY), [x] = arrivals(g), izmir = g.byName['Izmir'];
    expect(x.region).toBe(izmir.id);
    expect(nextBehind(g, izmir.id, new Set([izmir.id]))?.name).toBe('Istanbul');
    const r = row(/^A STRONGER ENEMY BESIDE IZMIR$/)!;
    expect(r.tip).toContain(' or fall back before it comes. Behind it lies Istanbul, and less than one division holds it.');
    // A town that has a warning of its own is not said twice, and one that a division holds is no open door.
    expect(nextBehind(g, izmir.id, new Set([izmir.id, g.byName['Istanbul'].id]))).toBeNull();
    load(TURKEY, (h) => { addCorps(h, 'TUR', 'The guard', 'inf', 2, h.byName['Istanbul'].id, {}); });
    expect(row(/^A STRONGER ENEMY BESIDE IZMIR$/)!.tip).not.toContain('Behind it lies');
  });

  it('MOVE THE ARMY does not say "no danger near" of the army there', () => {
    load(TURKEY);
    const page = TC.page('moves'), part = page.sections.find((s) => s.heading === 'A STRONGER ENEMY BESIDE IZMIR')!;
    expect(part.rows.map((r) => [r.title, r.lines])).toEqual([['One army may be driven out', ['At Izmir. No attack from there is worth making. Dig in, bring up more troops, or fall back before the enemy comes.']]]);
    expect(page.sections.some((s) => s.heading.startsWith('NOTHING WORTH DOING'))).toBe(false);
  });
});

// Britain, September 1940, on its own saved game (the same night): "CAIRO IS THREATENED" stood on the list, and the row of the
// army at El Alamein under it said "Behind it lies Cairo" as if nobody had.
describe('a town behind that has a warning of its own', () => {
  it('is not named a second time', () => {
    const g = load(text('whole-far-uk-sep1940')), cairo = g.byName['Cairo'];
    expect(row(/^CAIRO IS THREATENED$/)).toBeDefined();
    const [x] = arrivals(g).filter((a) => a.region !== cairo.id);
    expect(nextBehind(g, x.region, new Set([x.region]))?.name, 'the town behind is Cairo').toBe('Cairo');
    expect(row(/^A STRONGER ENEMY BESIDE /)!.tip).not.toContain('Behind it lies Cairo');
  });
});
