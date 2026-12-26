// Where the war he has needs no more corps, they go to the border his campaign asks for (the campaign's seventh batch, 26
// December 2026). A newcomer's Germany of June 1941: France beaten, Spain an ally, the Soviet Union at peace and the last
// objective of the long campaign. "57 corps find no place: the front is full", for the only front by land was Gibraltar's,
// and no press brought one of them to the Bug.
import { vi } from 'vitest';
// (the save is of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { describe, expect, it } from 'vitest';
import ship from '../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp?raw';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import type { Game } from '../src/campaign/types';
import { idleOf, planReserves } from '../src/campaign/reserves';
import { loadGame, saveGame } from '../src/campaign/save';
import { everyMonthRow, monthPlan } from '../unreal/TheaterCommand/Rules/moves-page';

interface Page { headline: string; top: { label: string }[]; sections: { heading: string; text: string; rows: { title: string }[] }[] }
interface Did { ok: boolean; note: string }
const TC = (globalThis as unknown as { TC: { load(text: string): unknown; save(): { text: string }; r2Ship(acts: string[]): unknown; page(id: string): Page; view(): { todo: { k: string; t: string; tip: string }[] }; act(a: string): Did; endMonth(): unknown; declare(on: string): Did } }).TC;
const SHIP: string[] = [];
for (const m of ship.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const JUNE = gunzipSync(readFileSync(new URL('./reserves/ger-1941-06-france-beaten.save.gz', import.meta.url))).toString();
const open = (change?: (g: Game) => void): void => {
  TC.load(JUNE);
  TC.r2Ship(SHIP);
  if (change) { const g = game(); change(g); TC.load(saveGame(g)); TC.r2Ship(SHIP); }
};
const game = (): Game => loadGame(TC.save().text)!;
const sent = (goals: { send: unknown[] }[]): number => goals.reduce((n, x) => n + x.send.length, 0);
const border = (p: Page): Page['sections'][number] | undefined => p.sections.find((s) => s.heading === 'TO THE BORDER WITH THE SOVIET UNION');

describe('the reserves a full front leaves over', () => {
  it('have a place on the border of the country his campaign asks him to fight, after every place in the war he has', () => {
    open();
    const g = game(), p = planReserves(g)!;
    expect(p.now.eve).toBe(false);
    expect(sent(p.border)).toBeGreaterThan(30);
    for (const x of p.border) {
      expect(x.front.war).toBe(false);
      expect(g.regions[x.front.region].nb.some((j) => g.regions[j].ctrl === 'SOV')).toBe(true);
    }
    // (each corps one order, and nobody by ship to a border at peace)
    const all = [...p.goals, ...p.close, ...p.border].flatMap((x) => x.send), one = new Set(all.map((w) => w.c));
    expect(one.size).toBe(all.length);
    expect(p.border.flatMap((x) => x.send).some((w) => w.sea)).toBe(false);
    expect([...p.full, ...p.ready, ...p.there].some((c) => one.has(c))).toBe(false);
    // (the war he has finds no place for them: a landing may take them all the same)
    expect(idleOf(p)).toEqual(expect.arrayContaining(p.border.flatMap((x) => x.send.map((w) => w.c))));
    const page = TC.page('moves');
    expect(page.headline).toMatch(/57 corps wait in the rear\. The front is full, and the border with the Soviet Union has room for \d+/);
    expect(border(page)!.text).toMatch(/^These places lie on the border with the Soviet Union\. Your campaign asks you to fight it, and you are at peace with it\./);
  });

  it('are named so on the chief\'s list, and go there at one press', () => {
    open();
    TC.act('moves:keep:0');
    const row = (): { t: string; tip: string } | undefined => TC.view().todo.find((r) => / WAIT IN THE REAR$/.test(r.t));
    expect(row()!.tip).toMatch(/ The front is full\. The border with the Soviet Union, which your campaign asks you to fight, has room for \d+ of them, first of all at /);
    const did = TC.act('moves:send');
    expect(did.ok).toBe(true);
    expect(did.note).toMatch(/^\d+ corps are on the road to \d+ places on the border with the Soviet Union: /);
    expect(row()).toBeUndefined();
    for (let i = 0; i < 3; i++) TC.endMonth();
    // (Those that stand there have their place: they wait in the rear no longer.)
    const p = planReserves(game())!;
    expect(p.there.length).toBeGreaterThan(20);
    expect(TC.page('moves').headline).toContain(` ${p.now.waiting.length - p.there.length} corps wait in the rear`);
  }, 120_000);

  it('go by the standing order only where an army is seen across it', () => {
    // (no Soviet corps in the field: the places want a guard each, and nobody goes until he presses)
    open((g) => { g.corps = g.corps.filter((c) => c.nat !== 'SOV'); for (const r of g.regions) r.units = r.units.filter((c) => c.nat !== 'SOV'); g.flags['sendk:GER'] = 1; });
    const g = game();
    expect(sent(planReserves(g)!.border)).toBeGreaterThan(0);
    expect(monthPlan(g)!.border).toEqual([]);
    expect(JSON.stringify(everyMonthRow(g, 'GER', true))).toContain('No army is seen on the other side of the border with the Soviet Union yet, so for now they stay.');
  });

  it('and once he is at war with it the border is a front like any other', () => {
    open();
    expect(TC.declare('SOV').ok).toBe(true);
    const p = planReserves(game())!;
    expect([p.now.border, p.border, p.there]).toEqual([[], [], []]);
    expect(sent(p.goals) + sent(p.close)).toBeGreaterThan(30);
    expect(border(TC.page('moves'))).toBeUndefined();
  });
});
