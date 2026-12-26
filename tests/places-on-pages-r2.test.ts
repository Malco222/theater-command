// Places as English says them on every page, card and answer (release 2, 25 December 2026): the month's card said "in
// Lorraine" and the same card opened again under REPORTS, the attack's own card, a province's jobs and the sentence after a
// battle said "at Lorraine". Words on their way to the screen: what is stored stays as it is.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { loadGame } from '../src/campaign/save';
import { placesSaid } from '../src/campaign/towns';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

/* eslint-disable @typescript-eslint/no-explicit-any */
const TC = (globalThis as unknown as { TC: any }).TC;
const saved = (name: string): string => readFileSync(`unreal/TheaterCommand/Tools/map_feel/${name}.save.json`, 'utf8') as string;
const open = (name: string): void => { TC.load(saved(name)); TC.view(); };
const place = (name: string): number => TC.find(name).region;
const game = () => loadGame(TC.save().text)!;
/** Every text of an answer that still says a stretch of country as a town. */
const wrong = (g: Game, x: unknown): string[] => {
  const out: string[] = [];
  const walk = (y: unknown): void => {
    if (typeof y === 'string') { if (placesSaid(g, y) !== y) out.push(y); }
    else if (y && typeof y === 'object') Object.values(y).forEach(walk);
  };
  walk(x);
  return out;
};

describe('a stretch of country is "in", on every page', () => {
  it('Germany, December 1941: the pages, every province and the cards of its attacks', () => {
    open('feel4-ger-dec1941');
    const g = game();
    for (const p of TC.view().pages as { id: string }[]) expect([p.id, wrong(g, TC.page(p.id))]).toEqual([p.id, []]);
    // (HEROES marks its news as seen; the other questions write nothing.)
    const before = TC.save().text;
    for (const r of g.regions) expect([r.name, wrong(g, TC.province(r.id))]).toEqual([r.name, []]);
    let cards = 0;
    for (const r of g.regions) {
      const ids = r.units.filter((c) => c.nat === g.human && !c.dead).map((c) => c.id);
      if (!ids.length) continue;
      for (const j of r.nb) {
        if (g.regions[j].ctrl === g.human) continue;
        const card = TC.previewAttack(ids, j, true);
        if (card) { cards++; expect([r.name, g.regions[j].name, wrong(g, card)]).toEqual([r.name, g.regions[j].name, []]); }
      }
    }
    expect(cards).toBeGreaterThan(10);
    expect(TC.province(place('Schleswig-Holstein')).jobs.map((x: { why?: string }) => x.why)).toContain('There are no troops of yours in Schleswig-Holstein to tear up the track.');
    expect(TC.save().text).toBe(before);
  }, 300000);

  it('a title is a label, not a sentence: "Essen, Ruhr" and "Soviet Union beaten" stand without their "the"', () => {
    open('feel4-ger-dec1941');
    const titles = (id: string): string[] => TC.page(id).sections.flatMap((s: { rows: { title: string }[] }) => s.rows.map((r) => r.title));
    expect(titles('home').some((t) => t.startsWith('Essen, Ruhr  ·  '))).toBe(true);
    expect(titles('goals').some((t) => t.endsWith('  Soviet Union beaten'))).toBe(true);
    expect(titles('heroes')).toContain('The ring in Courland  ·  XXV Corps');
  });

  it('the sentence after a battle, and the news of each country\'s turn; the war keeps its own words', () => {
    open('leftempty-ger-apr1940');
    const g = game(), ids = g.regions[place('Antwerp')].units.filter((c) => c.nat === 'GER' && !c.dead).map((c) => c.id);
    expect(TC.attack(ids, place('Flanders')).note).toMatch(/^Decisive victory in Flanders: /);
    const steps = TC.endMonth().steps as { note: string; allyNote?: string; nearNote?: string }[];
    expect(steps.length).toBeGreaterThan(3);
    expect(wrong(g, steps.map((x) => [x.note, x.allyNote, x.nearNote]))).toEqual([]);
    // (The rules' own line of the battle, as it is stored and read again.)
    expect(TC.save().text).toContain('at Flanders');
  }, 300000);
});
