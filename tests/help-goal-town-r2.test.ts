// Help for a town in danger, and the town it would come from (src/campaign/danger.ts, spared; Rules/moves-help.ts; the
// newcomer's playtest of 26 December 2026). Germany of March 1943, the British ashore in France: SEND THIS ONE beside "Rouen
// is threatened" took II Corps from Paris, a town Germany's long campaign asks for; now Paris stood on the list, and its button
// sent the same corps back from Rouen. The next month the same with the Somme.
import { vi } from 'vitest';
// (the save is of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { describe, expect, it } from 'vitest';
import { addCorps } from '../src/campaign/game';
import { helpTo } from '../src/campaign/danger';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
interface Page { sections: { heading: string; rows: { title: string; lines: string[]; buttons: { act: string }[] }[] }[] }
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const read = (name: string): string => readFileSync(new URL(`../unreal/TheaterCommand/${name}`, import.meta.url), 'utf8') as string;
const SHIP: string[] = [];
for (const m of read('Source/TheaterCommand/Release2Ship.cpp').matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const SAVE = gunzipSync(readFileSync(new URL('./next-aim/ger-1943-03-british-in-normandy.save.gz', import.meta.url))).toString() as string;
const open = (change: (g: Game) => void = () => {}): Game => {
  const g = loadGame(SAVE)!; change(g);
  TC().load(saveGame(g)); TC().r2Ship(SHIP);
  return loadGame((TC().save() as { text: string }).text)!;
};
const now = (): Game => loadGame((TC().save() as { text: string }).text)!;
const helps = () => (TC().page('moves') as Page).sections.find((x) => x.heading === 'HELP FOR A TOWN IN DANGER')?.rows ?? [];
const row = (what: RegExp): string => (TC().view() as { todo: { t: string; tip: string }[] }).todo.filter((x) => what.test(x.t)).map((x) => x.tip).join();
const field = (g: Game, name: string): string[] => g.byName[name].units.filter((c) => !c.dead && c.kind !== 'fort').map((c) => c.name).sort();

describe('help never comes from a town that needs it as much', () => {
  it('Paris keeps its last corps, and no row names them for Rouen', () => {
    const g = open();
    expect(field(g, 'Paris')).toEqual(['II Corps', 'Protectorate garrison']);
    expect(field(g, 'Rouen')).toEqual([]);
    expect(row(/BESIDE ROUEN/)).toMatch(/Nearest help: the army on the Somme, 1 month by road\./);
    expect(row(/BESIDE ROUEN/)).not.toMatch(/Paris/);
    expect(JSON.stringify(helps())).not.toMatch(/at Paris/);
    // For the capital every army comes: with it goes the country.
    const alone = helpTo(g, 'GER', g.byName.Rouen.id, [g.byName.Rouen.id])!;
    expect(alone.region).not.toBe(g.byName.Paris.id);
  });

  it('of an army larger than Paris needs the rest is named and sent, and Paris is not on the list for it', () => {
    const g = open((x) => { for (let i = 0; i < 4; i++) addCorps(x, 'GER', `Test ${i}`, 'inf', 3, 'Paris', {}); });
    expect(field(g, 'Paris')).toHaveLength(6);
    expect(row(/BESIDE ROUEN/)).toMatch(/Nearest help: four corps of the army at Paris, in reach this month\./);
    const act = helps()[0].buttons[0].act;
    expect(act).toBe(`moves:help:${g.byName.Rouen.id}`);
    expect(TC().act(act, -1)).toMatchObject({ ok: true, note: 'Four corps of the army at Paris are at Rouen.' });
    expect(field(now(), 'Paris')).toEqual(['II Corps', 'Protectorate garrison']);
    expect(field(now(), 'Rouen')).toHaveLength(4);
    expect(row(/PARIS/)).toBe('');
    // Orleans, no greater a town with the same enemy beside it, gets what Rouen can spare: two of the four stay.
    expect(TC().act(helps()[0].buttons[0].act, -1)).toMatchObject({ ok: true, note: 'Two corps of the army at Rouen are at Orleans.' });
    expect([field(now(), 'Rouen').length, field(now(), 'Orleans').length]).toEqual([2, 2]);
    expect(row(/ROUEN|ORLEANS|PARIS/)).toBe('');
  });
});
