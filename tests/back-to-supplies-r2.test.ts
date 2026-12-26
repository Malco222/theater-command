// Corps that hunger takes go back to supplied ground at one press (moves-fed.ts, a section of MOVE THE ARMY). The second
// night of whole campaigns, 26 December 2026, find 2: CORPS HAVE NO SUPPLIES stood in half of Japan's months in China and
// in nine of Italy's in Africa, and the way back was one march order a corps. Here, on Japan's own war of September 1940
// (eight corps in Szechwan): the row opens the page, the page names the nearest supplied ground with room,
// the press marches them there, the row is gone with it, and at the month's end they are fed.
import { vi } from 'vitest';
// (the save is of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { beforeAll, describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { fedPlan, savedAlready } from '../unreal/TheaterCommand/Rules/moves-fed';
import { ensureSupply, handsUpIn } from '../src/campaign/game';
import { loadGame } from '../src/campaign/save';
import type { Corps, Game } from '../src/campaign/types';

interface Btn { label: string; act: string; ok: boolean; tip: string }
interface Page { headline: string; top: Btn[]; sections: { heading: string; text: string; rows: { title: string; lines: string[]; buttons: Btn[] }[] }[] }
const TC = (globalThis as unknown as { TC: { load(text: string): unknown; save(): { text: string }; page(id: string): Page; act(a: string): { ok: boolean; note: string }; view(): { todo: { k: string; t: string; tip: string }[] }; endMonth(): unknown } }).TC;
const HEAD = 'BACK TO WHERE SUPPLIES REACH';
const row = () => TC.view().todo.find((r) => /CORPS HAVE NO SUPPLIES|A CORPS HAS NO SUPPLIES/.test(r.t));
const game = (): Game => { const g = loadGame(TC.save().text)!; ensureSupply(g); return g; };
const part = () => TC.page('moves').sections.find((x) => x.heading === HEAD);
let text = '';
beforeAll(() => { text = gunzipSync(readFileSync(new URL('../unreal/TheaterCommand/Tools/pacific_run/saves/jap-1940-09-no-supplies.json.gz', import.meta.url))).toString(); }, 60000);

describe('corps past the end of their supplies', () => {
  it('each place has its row: how long the stores last, where supplies reach, and how soon they are there', () => {
    const g = loadGame(text)!;
    ensureSupply(g);
    const plan = fedPlan(g);
    expect(plan.map((p) => g.regions[p.from].name)).toEqual(['Chengtu', 'Sikang', 'Kiating']);
    for (const p of plan) for (const x of p.go) { expect(g.supply!.JAP[x.to]).toBe(1); expect(x.left).toBeLessThanOrEqual(2); }
    TC.load(text);
    const r = row()!, s = part()!;
    expect([r.k, r.t]).toEqual(['page:moves', '8 CORPS HAVE NO SUPPLIES']);
    expect(r.tip).toMatch(/MOVE THE ARMY marches them back at one press\.$/);
    expect(s.rows).toHaveLength(3);
    expect(s.rows[0].title).toBe('Chengtu  \u00B7  2 corps');
    expect(s.rows[0].lines[0]).toMatch(/^Their stores last until this month ends\. Supplies reach .+: they are there this month\.$/);
    expect(s.rows[1].lines).toContain('That leaves nobody in Sikang.');
    expect(s.rows[2].buttons[0].label).toBe('MARCH ALL 5 BACK');
    expect(TC.page('moves').top[0]).toMatchObject({ label: 'MARCH 8 HUNGRY CORPS BACK', act: 'moves:fed', ok: true });
  }, 120000);

  it('one place goes at a press of its own; the press for all sends the rest, and who is saved is no longer counted', () => {
    TC.load(text);
    expect(TC.act('moves:fed:-7').ok).toBe(false);
    const g = game(), at = g.regions.find((r) => r.name === 'Chengtu')!, two = at.units.filter((c) => c.nat === 'JAP').map((c) => c.id);
    const of = (x: Game, ids: number[]): Corps[] => ids.map((id) => x.corps.find((c) => c.id === id)!);
    const one = TC.act(`moves:fed:${at.id}`), after = game();
    expect(one).toMatchObject({ ok: true });
    expect(one.note).toMatch(/^Two corps march back to .+ and are there this month\.$/);
    for (const c of of(after, two)) expect(savedAlready(after, c, handsUpIn(after, c) ?? 9)).toBe(true);
    expect(row()!.t).toBe('6 CORPS HAVE NO SUPPLIES');
    const hungry = fedPlan(after).flatMap((p) => p.go.map((x) => x.c.id));
    expect(hungry).toHaveLength(6);
    expect(TC.act('moves:fed').ok).toBe(true);
    expect(part()).toBeUndefined();
    TC.endMonth();
    const then = game();
    expect(of(then, [...two, ...hungry]).filter((c) => !c || c.dead)).toEqual([]);
    for (const c of of(then, two)) expect(c.supplied).toBe(true);
  }, 120000);
});
