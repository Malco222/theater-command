// NEW CORPS GO TO (release 2; the third campaign playtest of 24 December 2026, find 1: "New corps form in the capital and
// have no standing destination ... by a hand order when it is ready"). What is asked, through the game's own functions:
//
// 1. His standing order, set on the page MOVE THE ARMY: they stay where they form (as now), the thinnest front, or one
//    province of his choice, the one picked on the map. It is kept with the saved game, in one flag that is there only
//    once he has given it.
// 2. A corps raised for him that is ready as a month opens gets the march order by itself, and one line says so for all.
// 3. Where the place has fallen or has no room, the thinnest front takes its place, and the line says so.
// 4. With no such order nothing is written and nobody marches.
import { describe, expect, it } from 'vitest';
import { addCorps, createGame, hasRoom, headline } from '../src/campaign/game';
import { marchOf } from '../src/campaign/marches';
import { newCorpsTo, sendNewCorps, setNewCorpsTo } from '../src/campaign/reserves';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Corps, Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

interface Button { label: string; act: string; ok: boolean; tip: string }
interface PageLike { sections: { heading: string; rows: { title: string; lines: string[]; buttons: Button[] }[] }[] }
interface Bridge {
  load(text: string): unknown;
  page(id: string, region?: number): PageLike | null;
  act(action: string, region?: number): { ok: boolean; note: string };
  endMonth(): { headlines: { text: string; nat: string }[] };
  save(): { text: string };
}
const TC = (globalThis as Record<string, unknown>).TC as Bridge;

const ME = 'FRA';
const START = ((): string => {
  const g = startOpen(createGame(25, ME));
  let guard = 0;
  while (!humanUp(g) && guard++ < 400) stepAI(g);
  beginHuman(g);
  return saveGame(g);
})();
const at = (g: Game, name: string): number => g.byName[name].id;
const now = (): Game => loadGame(TC.save().text)!;
const newRow = (region = -1): PageLike['sections'][number]['rows'][number] => TC.page('moves', region)!.sections.find((x) => x.heading === 'NEW CORPS')!.rows[0];
/** A corps on order that is ready as the next month opens, as his BUILD board would have ordered it. */
function order(g: Game, name: string, where = 'Paris'): void {
  g.nations[ME].queue.push({ id: g.nextBuild++, what: 'corps', kind: 'inf', divs: 3, name, region: at(g, where), ordered: g.turn - 2, eta: g.turn + 1, cost: 1 } as Game['nations'][string]['queue'][number]);
}
/** A corps that became ready this month, with the news that says so. */
function born(g: Game, name: string, where = 'Paris'): Corps {
  const c = addCorps(g, ME, name, 'inf', 3, at(g, where), {});
  headline(g, 'info', `${name} has finished forming at ${where} and is ready for orders.`, ME, c.reg, { ready: 'corps', unit: c.id });
  return c;
}

describe('the order', () => {
  it('is set on the page, names the province picked on the map, and leaves nothing in the save when it is taken back', () => {
    TC.load(START);
    const g = now(), before = TC.save().text, metz = at(g, 'Lorraine');
    expect(newRow().title).toBe('New corps stay where they form');
    expect(newRow().buttons.map((b) => b.act)).toEqual(['moves:new:front']);
    // With a province of his picked on the map, the button names it; with an enemy's, there is none.
    expect(newRow(metz).buttons.map((b) => b.label)).toEqual(['TO THE THINNEST FRONT', 'NEW CORPS GO TO LORRAINE']);
    expect(newRow(at(g, 'Berlin')).buttons.map((b) => b.act)).toEqual(['moves:new:front']);
    expect(TC.save().text).toBe(before);
    expect(TC.act(`moves:new:${metz}`, metz)).toMatchObject({ ok: true, note: 'New corps go to Lorraine from now on.' });
    expect(newCorpsTo(now())).toEqual({ to: 'place', region: metz });
    expect(newRow().title).toBe('New corps go to Lorraine');
    expect(TC.act('moves:new:front').ok).toBe(true);
    expect(newCorpsTo(now())).toEqual({ to: 'front' });
    expect(TC.act(`moves:new:${at(g, 'Berlin')}`).ok).toBe(false);
    expect(TC.act('moves:new:home').ok).toBe(true);
    expect(now().flags.newto).toBeUndefined();
    expect(TC.save().text).toBe(before);
  });
});

describe('a corps that is ready as the month opens', () => {
  it('marches to the place he named, and one line tells of both', () => {
    const g = loadGame(START)!;
    order(g, 'Test Corps One'); order(g, 'Test Corps Two');
    setNewCorpsTo(g, { to: 'place', region: at(g, 'Gascony') });
    TC.load(saveGame(g));
    const news = TC.endMonth().headlines.map((h) => h.text);
    const told = news.filter((t) => /new corps/i.test(t));
    expect(told.length).toBe(1);
    expect(told[0]).toMatch(/^2 new corps (are on the road to Gascony: about (a|\d+) months?|have marched to Gascony)\.$/);
    const h = now(), two = h.corps.filter((c) => /^Test Corps/.test(c.name));
    expect(two.length).toBe(2);
    for (const c of two) expect(c.reg === at(h, 'Gascony') || marchOf(h, c) === at(h, 'Gascony')).toBe(true);
    // They get there by themselves: no order of his is wanted.
    for (let m = 0; m < 2; m++) TC.endMonth();
    const later = now();
    expect(later.corps.filter((c) => /^Test Corps/.test(c.name)).map((c) => later.regions[c.reg].name)).toEqual(['Gascony', 'Gascony']);
  }, 60_000);

  it('with no order it stays where it formed, as ever', () => {
    const g = loadGame(START)!;
    order(g, 'Test Corps One');
    TC.load(saveGame(g));
    const news = TC.endMonth().headlines.map((h) => h.text);
    expect(news.some((t) => /new corps/i.test(t))).toBe(false);
    const h = now(), c = h.corps.find((x) => x.name === 'Test Corps One')!;
    expect(h.regions[c.reg].name).toBe('Paris');
    expect(marchOf(h, c)).toBe(-1);
    expect(sendNewCorps(h)).toBeNull();
  }, 60_000);

  it('to the thinnest front: it is bound for a place beside the enemy', () => {
    const g = loadGame(START)!;
    setNewCorpsTo(g, { to: 'front' });
    const c = born(g, 'Test Corps One');
    const line = sendNewCorps(g)!;
    const to = marchOf(g, c) >= 0 ? marchOf(g, c) : c.reg;
    expect(g.regions[to].nb.some((j) => g.regions[j].ctrl === 'GER')).toBe(true);
    expect(line.note).toMatch(new RegExp(`^A new corps, Test Corps One, (is on the road to|has marched to) .*${g.regions[to].name}`));
    expect(line.corps).toEqual([c.id]);
    // (Asked again it orders nobody twice.)
    expect(sendNewCorps(g)).toBeNull();
  });

  it('where the place has fallen or is full, the thinnest front takes its place and the line says so', () => {
    const lost = loadGame(START)!;
    setNewCorpsTo(lost, { to: 'place', region: at(lost, 'Corsica') });
    lost.regions[at(lost, 'Corsica')].ctrl = 'GER';
    const a = born(lost, 'Test Corps One');
    expect(sendNewCorps(lost)!.note).toMatch(/^A new corps, Test Corps One, .+\. Corsica is no longer your side's, so it goes to the thinnest front\.$/);
    expect(marchOf(lost, a) >= 0 || a.reg !== at(lost, 'Paris')).toBe(true);
    // (The order itself stands: the place may be won back.)
    expect(newCorpsTo(lost)).toEqual({ to: 'place', region: at(lost, 'Corsica') });

    const full = loadGame(START)!, r = full.byName.Gascony;
    const one = born(full, 'Test Corps One'), two = born(full, 'Test Corps Two');
    for (let k = 0; k < 12; k++) { const c = addCorps(full, ME, `Filler ${k}`, 'inf', 1, r.id, {}); if (!hasRoom(full, r, c)) break; }
    while (r.units.length > 4) { const c = r.units.pop()!; c.dead = true; }
    setNewCorpsTo(full, { to: 'place', region: r.id });
    const note = sendNewCorps(full)!.note;
    expect(note).toMatch(/^2 new corps are on the road to the front, 1 to .+ and 1 to .+: about .+\. Gascony has no room for more, so the others? goe?s? to the thinnest front\.$/);
    expect([one, two].filter((c) => marchOf(full, c) === r.id || c.reg === r.id).length).toBe(1);
  });
});
