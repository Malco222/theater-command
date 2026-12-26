// The way back to supplies (moves-fed.ts) ends at the depot itself, not only on the ground round it. The supply map holds 0
// where supplies do not reach, 1 where they do and 2 at the place they come from: read as "1 or not", a depot was no fed ground, and a
// corps that stood in one still counted as hungry.
// (The second night of whole campaigns, 26 December 2026.)
import { beforeAll, describe, expect, it, vi } from 'vitest';
vi.hoisted(() => { (globalThis as unknown as { TC_FAR: number }).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { addCorps, atWar, computeSupply, handsUpIn, removeCorps, setWar } from '../src/campaign/game';
import { marchOf } from '../src/campaign/marches';
import { corpsMood } from '../src/campaign/morale';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Corps, Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { fedPlan, savedAlready } from '../unreal/TheaterCommand/Rules/moves-fed';
import { helpHalf } from '../unreal/TheaterCommand/Rules/moves-help';

type Call = (...a: unknown[]) => unknown;
interface Page { sections: { heading: string; rows: { title: string; lines: string[]; buttons: { label: string; act: string }[] }[] }[] }
interface Todo { k: string; t: string; tip: string }
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const game = (): Game => loadGame((TC().save() as { text: string }).text)!;
const SHIP: string[] = [];
for (const m of (readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', import.meta.url), 'utf8') as string).matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
let start = '';
beforeAll(() => { TC().start({ human: 'ITA', view: 'grand', seed: 7, world: true, ship: SHIP }); start = (TC().save() as { text: string }).text; }, 180000);

/** Italy at war with Britain, `mine` its own ground, `foe` a British corps', and corps of its own at places, each with so much order left and so many moves. */
function set(mine: string[], at: [string, number][], foe?: string, ap = 3): { g: Game; ids: number[] } {
  const g = loadGame(start)!, ids: number[] = [];
  if (!atWar(g, 'ITA', 'UK')) setWar(g, 'ITA', 'UK');
  for (const name of [...mine, ...(foe ? [foe] : [])]) {
    const r = g.byName[name];
    for (const c of [...r.units, ...(r.garr ?? [])]) removeCorps(g, c);
    r.ctrl = name === foe ? 'UK' : 'ITA';
  }
  at.forEach(([name, org], i) => ids.push(Object.assign(addCorps(g, 'ITA', `Test Corps ${i + 1}`, 'inf', 2, name, {}), { org, ap }).id));
  if (foe) addCorps(g, 'UK', 'Western Force', 'inf', 3, foe, {});
  computeSupply(g);
  TC().load(saveGame(g)); TC().r2Ship(SHIP);
  return { g: game(), ids };
}
const row = (): Todo | undefined => (TC().view() as { todo: Todo[] }).todo.find((x) => /NO SUPPLIES$/.test(x.t));
const section = (): Page['sections'][number] | undefined => (TC().page('moves') as Page).sections.find((x) => x.heading === 'BACK TO WHERE SUPPLIES REACH');
const of = (g: Game, id: number): Corps => g.corps.find((c) => c.id === id)!;

describe('hungry corps beside the depot', () => {
  it('two at Khartoum go to Kassala, the depot itself, and nobody tells of them again', () => {
    const { g, ids } = set(['Kassala', 'Khartoum'], [['Khartoum', 0.3], ['Khartoum', 0.6]]), kassala = g.byName.Kassala.id;
    expect(ids.map((id) => handsUpIn(g, of(g, id)))).toEqual([1, 2]);
    // (1: his supplies reach Kassala. 2: they come from Kassala itself. Either way it feeds them.)
    for (const reach of [1, 2]) {
      const x = loadGame(saveGame(g))!;
      computeSupply(x);
      for (let i = 0; i < x.supply.ITA.length; i++) x.supply.ITA[i] = i === kassala ? reach : 0;
      expect(fedPlan(x)).toMatchObject([{ go: [{ to: kassala, months: 0, left: 1 }, { to: kassala, months: 0, left: 2 }], stuck: [] }]);
      expect(savedAlready(x, Object.assign(of(x, ids[0]), { reg: kassala }), 1)).toBe(true);
    }
    expect(row()).toMatchObject({ k: 'page:moves', t: '2 CORPS HAVE NO SUPPLIES', tip: expect.stringMatching(/Kassala/) });
    expect(section()!.rows[0].lines[0]).toBe('Their stores last until this month ends. Supplies reach Kassala: they are there this month.');
    expect(TC().act('moves:fed', -1)).toMatchObject({ ok: true, note: 'Two corps march back to Kassala and are there this month.' });
    expect(ids.map((id) => of(game(), id).reg)).toEqual([kassala, kassala]);
    expect([row(), section()]).toEqual([undefined, undefined]);
    // (Its own card said "march it back" of a corps that was back.)
    expect(corpsMood(game(), of(game(), ids[0])).restLine).toBe('Back on ground its supplies reach: they come up to it as this month ends. Until then it still fights hungry.');
    TC().endMonth();
    expect(ids.map((id) => { const c = of(game(), id); return [c?.dead, c?.supplied]; })).toEqual([[false, true], [false, true]]);
  });

  it('a march that is there as the next month opens is in time for a corps with stores for two', () => {
    const { g, ids } = set(['Kassala', 'Khartoum', 'El Obeid', 'En Nahud'], [['En Nahud', 0.7]], undefined, 1), p = fedPlan(g);
    expect([handsUpIn(g, of(g, ids[0])), p[0].go[0].months]).toEqual([2, 1]);
    expect(section()!.rows[0].lines.join(' ')).not.toMatch(/may not get there in time/);
    expect(TC().act('moves:fed', -1)).toMatchObject({ ok: true });
    expect([marchOf(game(), of(game(), ids[0])), row()]).toEqual([p[0].go[0].to, undefined]);
  });

  it('help for a town in danger says where no supplies would reach it', () => {
    const help = (town: string, from: string): string[] => {
      const { g } = set([town, from], [[from, 1], [from, 1]]), r = g.byName[town];
      return helpHalf(g, true, [{ region: r.id, town, words: 'In danger.', shut: false }], new Uint8Array(g.regions.length).fill(1), new Set()).sections[0].rows[0].lines;
    };
    expect(help('Khartoum', 'Kassala')).toContain('No supplies would reach them at Khartoum.');
    expect(help('Kassala', 'Keren').some((x) => /supplies/.test(x))).toBe(false);
  });
});
