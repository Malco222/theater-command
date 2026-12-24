// Peace by asking where nothing is scripted (release 2, src/campaign/parley.ts 'sand'; 24 December 2026). At Anything
// goes with its switch on, the wars are dealt by the seed and any two countries may be in one, so the rule reads every
// war of the player's own country there, and three of its numbers are the sandbox's own: four months running, a navy
// of a few small ships (or any navy at a country with no shore) cannot come at you by sea, and every province counts as
// ground, with a small country asked for a share of what it owns. Here: Bolivia against Paraguay from the first claim
// to the peace and its truce, the sea read for a country with no shore and for small navies, the lead by a country's
// size, the words of the card, and that at every other stop, and at Anything goes with the switch off, the rule reads
// exactly as it did.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { addCorps, atWar, capture, createGame, removeCorps, setWar } from '../src/campaign/game';
import { goalOf } from '../src/campaign/goals';
import { noScript } from '../src/campaign/noscript';
import {
  PARLEY, parleyAsk, parleyCard, parleyFoes, parleyGround, parleyLead, parleyMonth, parleyMonths, parleyNeed, parleyOffer, parleyOn, parleyRead,
  parleySea, parleySigns, parleyView, setParley, truceBars, truceLeft,
} from '../src/campaign/parley';
import { setNoscript } from '../src/campaign/sandbox';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';

interface Button { label: string; act: string; ok: boolean; tip: string }
interface Page { title: string; headline: string; note: string; sections: { heading: string; rows: { nat: string; lines: string[]; buttons: Button[] }[] }[] }
const TC = (globalThis as unknown as { TC: { load(text: string): unknown; save(): { text: string }; view(): { pages: { id: string }[] }; page(id: string): Page | null; act(a: string): { ok: boolean; note: string } } }).TC;

/** A grand campaign on the whole world, seated as told, at a stop of the dial, the sandbox's switch on or off, Peace by asking on. */
function seated(nat: string, stop = 5, sand = true, seed = 17): Game {
  const g = startOpen(createGame(seed, nat));
  if (stop !== 3) g.flags.hist = stop;
  if (sand) setNoscript(g, true);
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  setParley(g, true);
  beginHuman(g);
  return g;
}
const opening = (g: Game, n = 1): void => { for (let i = 0; i < n; i++) { g.turn++; parleyMonth(g); } };
function take(g: Game, names: string[], by: string): void {
  for (const name of names) {
    const r = g.byName[name];
    for (const c of [...r.units, ...(r.garr ?? [])]) if (c.nat !== by) removeCorps(g, c);
    capture(g, r, by);
  }
}
const worn = (g: Game, nat: string, str: number): void => { for (const c of g.corps) if (c.nat === nat && !c.dead) c.str = str; };
/** The ground taken and held: nobody of the old holder left on it, and a corps of the taker's standing there. */
function hold(g: Game, name: string, by: string): void {
  take(g, [name], by);
  const like = g.corps.find((c) => c.nat === by && !c.dead && c.kind !== 'fort')!;
  addCorps(g, by, 'Army of the frontier', like.kind, 4, name, {});
}
/** A country's provinces that are not its capital and have no worth of their own, those beside the other's ground first. */
const plain = (g: Game, of: string, beside: string): string[] =>
  g.regions.filter((r) => r.owner === of && r.ctrl === of && !r.cap && !r.vp).sort((a, b) => Number(b.nb.some((j) => g.regions[j].ctrl === beside)) - Number(a.nb.some((j) => g.regions[j].ctrl === beside)) || a.id - b.id).map((r) => r.name);
/** The war between two that the first day did not deal: at war as the campaign's own declaration leaves them. */
function war(g: Game, a: string, b: string): void { if (!atWar(g, a, b)) { setWar(g, a, b); g.flags[`war:${a}:${b}`] = g.turn; } }

describe('where it reads at Anything goes', () => {
  it('any war of the player\'s own country, with the sandbox\'s switch on; with it off, and at every other stop, only Japan\'s', () => {
    const g = seated('BOL');
    expect(noScript(g)).toBe(true);
    expect(parleyOn(g)).toBe(true);
    war(g, 'BOL', 'PAR');
    expect(parleyFoes(g)).toContain('PAR');
    expect(parleyCard(g, 'PAR')).not.toBeNull();
    expect(parleyNeed(g)).toBe(PARLEY.sand.months);
    for (const [stop, sand] of [[5, false], [3, true], [4, true]] as const) {
      const h = seated('BOL', stop, sand);
      war(h, 'BOL', 'PAR');
      expect(noScript(h), `${stop}`).toBe(false);
      expect(parleyFoes(h), `${stop}`).toEqual([]);
      expect(parleyCard(h, 'PAR'), `${stop}`).toBeNull();
      expect(parleyView(h), `${stop}`).toBeNull();
      expect(parleyNeed(h), `${stop}`).toBe(PARLEY.months);
      expect(parleyLead(h, 'PAR'), `${stop}`).toBe(PARLEY.lead);
      // (and a province with no worth counts for nothing there, as before)
      take(h, plain(h, 'PAR', 'BOL').slice(0, 1), 'BOL');
      expect(parleyGround(h, 'BOL', 'PAR')).toMatchObject({ lost: 0, taken: 0, met: false });
    }
  }, 600000);
});

describe('the three conditions where nothing is scripted', () => {
  it('by sea: no navy comes at a country with no shore, and a few small ships carry no army over', () => {
    const g = seated('BOL');
    // (Chile's navy is a small one, Britain's is not; Bolivia has no shore, Peru has one)
    const chile = parleySea(g, 'BOL', 'CHL'), britain = parleySea(g, 'BOL', 'UK');
    expect(chile.his).toBeGreaterThan(0);
    expect(chile.his).toBeLessThan(PARLEY.sand.fleet);
    expect(britain.his).toBeGreaterThan(PARLEY.sand.fleet);
    expect(chile.yours).toBe(0);
    expect(chile.met).toBe(true);
    expect(britain.met).toBe(true);
    expect(parleySea(g, 'PER', 'CHL').met).toBe(true);
    expect(parleySea(g, 'PER', 'UK').met).toBe(false);
    // (the same map with the switch off: the old reading, by which Bolivia could never have peace of Chile)
    setNoscript(g, false);
    expect(parleySea(g, 'BOL', 'CHL').met).toBe(false);
    expect(parleySea(g, 'BOL', 'UK').met).toBe(false);
    expect(parleySea(g, 'PER', 'CHL').met).toBe(false);
  }, 600000);

  it('ground: every province counts, and a small country is asked for a share of what it owns', () => {
    const g = seated('BOL');
    expect(parleyLead(g, 'PAR')).toBe(1);
    for (const big of ['USA', 'UK', 'SOV', 'JAP', 'GER']) expect(parleyLead(g, big), big).toBe(PARLEY.lead);
    const mid = ['BOL', 'PER', 'CHL', 'HUN', 'GRE'].map((n) => parleyLead(g, n));
    for (const k of mid) { expect(k).toBeGreaterThanOrEqual(1); expect(k).toBeLessThanOrEqual(PARLEY.lead); }
    expect(Math.max(...mid)).toBeGreaterThan(1);
    war(g, 'BOL', 'PAR');
    expect(parleyGround(g, 'BOL', 'PAR')).toMatchObject({ lost: 0, taken: 0, met: false });
    // (not yet: the card names what would count, each place with its number)
    const card = parleyCard(g, 'PAR')!;
    expect(card.rows[2].met).toBe(false);
    expect(card.rows[2].now).toMatch(/You are 1 short/);
    expect(card.rows[2].now).toMatch(/\(1\)/);
    expect(card.label).toContain(`${PARLEY.sand.months} months running`);
    const [chaco] = plain(g, 'PAR', 'BOL');
    take(g, [chaco], 'BOL');
    expect(parleyGround(g, 'BOL', 'PAR')).toMatchObject({ lost: 1, taken: 0, met: true });
    // (and what Paraguay takes of Bolivia's counts against it)
    take(g, plain(g, 'BOL', 'PAR').slice(0, 1), 'PAR');
    expect(parleyGround(g, 'BOL', 'PAR')).toMatchObject({ lost: 1, taken: 1, met: false });
  }, 600000);
});

describe('Bolivia against Paraguay: the ground won, and then a peace', () => {
  it('four months with the ground held and Paraguay\'s army beaten at the front, and Paraguay offers peace; asked, it signs, and a truce follows', () => {
    const g = seated('BOL');
    war(g, 'BOL', 'PAR');
    const [chaco] = plain(g, 'PAR', 'BOL');
    hold(g, chaco, 'BOL');
    // (an army as strong as Bolivia's at the front: no peace, however long)
    opening(g, 6);
    const even = parleyRead(g, 'BOL', 'PAR');
    if (!even.land) { expect(parleyMonths(g, 'PAR')).toBe(0); expect(parleySigns(g, 'PAR')).toBe(false); expect(parleyAsk(g, 'PAR').ok).toBe(false); }
    worn(g, 'PAR', 0.15);
    expect(parleyRead(g, 'BOL', 'PAR')).toEqual({ sea: true, land: true, ground: true, all: true });
    const from = g.flags['parley:n:BOL:PAR'] ?? 0;
    if (!from) {
      opening(g, PARLEY.sand.months - 1);
      expect(parleySigns(g, 'PAR')).toBe(false);
      expect(parleyAsk(g, 'PAR').said).toMatch(/will not talk yet/);
      opening(g);
    }
    expect(parleyMonths(g, 'PAR')).toBeGreaterThanOrEqual(PARLEY.sand.months);
    expect(parleySigns(g, 'PAR')).toBe(true);
    expect(parleyOffer(g, 'PAR')).toBe(true);
    expect(g.headlines.some((h) => /Paraguay offers peace/.test(h.head ?? ''))).toBe(true);
    const card = parleyCard(g, 'PAR')!;
    expect(card.signs).toBe(true);
    expect(card.lines.join(' ')).toContain(`You would keep ${chaco}`);
    // (a save keeps the count and the offer)
    const again = loadGame(saveGame(g))!;
    expect(parleyCard(again, 'PAR')).toEqual(card);
    // (the bold goal asks for Paraguay beaten only where Paraguay is the quarrel; whichever it is, the short one is not undone by a peace)
    const short = goalOf(g, 'BOL', 'short');
    const said = parleyAsk(g, 'PAR');
    expect(said.ok).toBe(true);
    expect(said.said).toMatch(/makes peace with Paraguay and keeps/);
    expect(atWar(g, 'BOL', 'PAR')).toBe(false);
    expect(g.byName[chaco]).toMatchObject({ owner: 'BOL', ctrl: 'BOL' });
    expect(truceLeft(g, 'BOL', 'PAR')).toBe(PARLEY.truce);
    expect(truceBars(g, 'PAR', 'BOL')).toBe(true);
    expect(goalOf(g, 'BOL', 'short')).toEqual(short);
    expect(parleyView(g)!.truces.map((t) => t.nat)).toEqual(['PAR']);
  }, 600000);

  it('a Paraguay that has taken as much as it lost does not sign, and neither does one whose army still stands at the front', () => {
    const g = seated('BOL');
    war(g, 'BOL', 'PAR');
    hold(g, plain(g, 'PAR', 'BOL')[0], 'BOL');
    take(g, plain(g, 'BOL', 'PAR').slice(0, 1), 'PAR');
    worn(g, 'PAR', 0.15);
    opening(g, 8);
    expect(parleySigns(g, 'PAR')).toBe(false);
    expect(parleyAsk(g, 'PAR').said).toMatch(/has not lost more ground to you than it has taken from you/);
    const h = seated('BOL');
    war(h, 'BOL', 'PAR');
    hold(h, plain(h, 'PAR', 'BOL')[0], 'BOL');
    worn(h, 'BOL', 0.15);
    opening(h, 8);
    expect(parleyRead(h, 'BOL', 'PAR').land).toBe(false);
    expect(parleySigns(h, 'PAR')).toBe(false);
    expect(parleyAsk(h, 'PAR').said).toMatch(/can still come at you by land/);
  }, 600000);
});

describe('what the player reads (campaign-bridge.ts)', () => {
  it('the room PEACE TALKS opens for a small war, says four months, and its button makes the peace', () => {
    const g = seated('BOL');
    war(g, 'BOL', 'PAR');
    const [chaco] = plain(g, 'PAR', 'BOL');
    hold(g, chaco, 'BOL');
    worn(g, 'PAR', 0.15);
    opening(g, 2);
    TC.load(saveGame(g));
    expect(TC.view().pages.map((p) => p.id)).toContain('peace');
    let page = TC.page('peace')!;
    expect(page.note).toContain(`for ${PARLEY.sand.months} months running`);
    let row = page.sections[0].rows.find((r) => r.nat === 'PAR')!;
    expect(row.lines.join(' ')).toMatch(/It cannot come at you by sea: Yes\./);
    expect(row.lines.join(' ')).toContain(`2 of ${PARLEY.sand.months} months.`);
    expect(row.lines.join(' ')).not.toMatch(/undefined|NaN|\{|\}|\bPAR\b|\bBOL\b/);
    expect(TC.act('parley:ask:PAR')).toMatchObject({ ok: false });
    // (the Options switch says where it reads)
    expect(TC.act('parleyrule:on').note).toContain('At Anything goes it reads every war of yours');
    opening(g, PARLEY.sand.months - 2);
    TC.load(saveGame(g));
    page = TC.page('peace')!;
    row = page.sections[0].rows.find((r) => r.nat === 'PAR')!;
    expect(row.lines.join(' ')).toContain(`You would keep ${chaco}`);
    expect(row.buttons[0].act).toBe('parley:accept:PAR');
    const done = TC.act('parley:accept:PAR');
    expect(done.ok).toBe(true);
    expect(done.note).toMatch(/makes peace with Paraguay/);
    const after = loadGame(TC.save().text)!;
    expect(atWar(after, 'BOL', 'PAR')).toBe(false);
    expect(after.byName[chaco].owner).toBe('BOL');
  }, 600000);
});
