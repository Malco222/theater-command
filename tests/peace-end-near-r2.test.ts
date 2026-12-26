// The end that needs no treaty, said on PEACE TALKS (parley.ts fallLine; words only, 25 December 2026). A playtest as
// America: Tokyo and nine more home provinces American, PEACE TALKS said "You are 20 short" and "0 of 4 months", and a
// month later Japan gave up, with no line anywhere that said so. Here: nothing is said of an enemy that stands; an
// enemy whose capital is taken or under siege, or whose will is in the red, is said to give up once its will is spent,
// with what he can see of it on the map; one the fall's own check would end this month is said to be about to, and
// that check then ends it; one with no will left whose capital stands free is said to stand, and stands; the question
// changes nothing in the campaign; and the page the 3D game draws carries the line in green. And, from the playtest by
// hand of 25 December 2026: an enemy near its end with whom there are no talks (Germany, from any chair) has its line
// in the room too, in a section of its own with nothing to ask; a player at war only with such enemies has the room;
// and an enemy about to give up is the room's headline and one row of the chief's list.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { beforeAll, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { capitalLost, capture, checkCollapse, collapseScore, collapseTo, createGame, homeLost, removeCorps, setWar } from '../src/campaign/game';
import { PARLEY, fallLine, fallRead, parleyCard, parleyFalls, parleyHas, parleyView, setParley } from '../src/campaign/parley';
import { loadGame, saveGame } from '../src/campaign/save';
import { SIEGE } from '../src/campaign/siege';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';

interface Row { nat: string; title: string; lines: string[]; tones?: string[]; buttons?: unknown[] }
interface Page { id: string; headline: string; note: string; sections: { heading: string; rows: Row[] }[] }
interface Todo { k: string; t: string; tip: string; tone?: number }
const TC = (globalThis as unknown as { TC: { load(text: string): unknown; page(id: string): Page | null; view(): { todo: Todo[] }; pages?(): unknown } }).TC;
const S = PARLEY.says;

let base = '';
/** America seated on the whole world at the free stop, at war with Japan, Peace by asking and the siege's rules on. */
beforeAll(() => {
  const g = startOpen(createGame(17, 'USA'));
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  setParley(g, true);
  g.flags.sieges = 1;
  beginHuman(g);
  setWar(g, 'USA', 'JAP');
  base = saveGame(g);
}, 300000);
const fresh = (): Game => loadGame(base)!;
/** Ground taken as a war takes it: nobody of the old holder left on it, and the province in the taker's hands. */
function take(g: Game, names: string[], by: string): void {
  for (const name of names) {
    const r = g.byName[name];
    for (const c of [...r.units, ...(r.garr ?? [])]) if (c.nat !== by) removeCorps(g, c);
    capture(g, r, by);
  }
}
const will = (g: Game): number => 1 - collapseScore(g, 'JAP') / g.nations.JAP.resilience;
const pct = (v: number): number => Math.max(1, Math.round(v * 100));

describe('PEACE TALKS says when an enemy is near its end with no treaty', () => {
  it('says nothing of an enemy that stands, of the player, or of a fallen country', () => {
    const g = fresh();
    expect(parleyCard(g, 'JAP')).not.toBeNull();
    expect(capitalLost(g, 'JAP')).toBe(0);
    expect(will(g)).toBeGreaterThan(PARLEY.fall.alarm);
    expect(fallLine(g, 'USA', 'JAP')).toBe('');
    expect(parleyCard(g, 'JAP')!.fall).toBe('');
    expect(parleyCard(g, 'JAP')!.lines.some((l) => /without a treaty/.test(l))).toBe(false);
    // (his own country decides for itself when it is beaten)
    expect(fallLine(g, 'JAP', 'USA')).toBe('');
    g.nations.JAP.alive = false;
    expect(fallLine(g, 'USA', 'JAP')).toBe('');
  });

  it('a capital taken: what is left of its will, whose the capital is, the homeland lost, and what counts', () => {
    const g = fresh();
    take(g, ['Tokyo'], 'USA');
    expect(g.nations.JAP.alive).toBe(true);
    expect(capitalLost(g, 'JAP')).toBe(1);
    const w = will(g), home = homeLost(g, 'JAP');
    expect(w).toBeGreaterThan(0);
    const line = fallLine(g, 'USA', 'JAP');
    expect(line).toBe(`Japan gives up without a treaty once its will to fight is spent: about ${pct(w)}% is left. Its capital is yours. ${pct(home)}% of its homeland is in enemy hands. Its capital counts most, then its homeland, then its army's losses.`);
    // (on the card, after the line that says it will not talk yet)
    const c = parleyCard(g, 'JAP')!;
    expect(c.fall).toBe(line);
    expect(c.lines.indexOf(line)).toBe(c.lines.indexOf(c.then) + 1);
    // (no key of the rules and no country's code in what he reads)
    expect(line).not.toMatch(/\{|\}|JAP|USA|undefined|NaN/);
  });

  it('a capital in an ally\'s hands is said to be in that ally\'s', () => {
    const g = fresh();
    if (!g.nations.UK.atWar.includes('JAP')) setWar(g, 'UK', 'JAP');
    take(g, ['Tokyo'], 'UK');
    expect(g.nations.JAP.alive).toBe(true);
    const line = fallLine(g, 'USA', 'JAP');
    expect(line).toMatch(/ Its capital is in (Britain|the United Kingdom|Great Britain)'s hands\. /);
    expect(line).not.toContain(S.fallCapYours);
  });

  it('a will in the red with the capital its own is said too, and a will above the red line is not', () => {
    const g = fresh();
    // (one home province in enemy hands, so that something is lost, and the capital free)
    take(g, ['Sapporo'], 'USA');
    expect(capitalLost(g, 'JAP')).toBe(0);
    const score = collapseScore(g, 'JAP');
    expect(score).toBeGreaterThan(0);
    g.nations.JAP.resilience = score / (1 - PARLEY.fall.alarm + 0.05);
    expect(will(g)).toBeLessThan(PARLEY.fall.alarm);
    expect(fallLine(g, 'USA', 'JAP')).toBe(`Japan gives up without a treaty once its will to fight is spent: about ${pct(will(g))}% is left. ${pct(homeLost(g, 'JAP'))}% of its homeland is in enemy hands. ${S.fallWeighs}`);
    g.nations.JAP.resilience = score / (1 - PARLEY.fall.alarm - 0.05);
    expect(will(g)).toBeGreaterThan(PARLEY.fall.alarm);
    expect(fallLine(g, 'USA', 'JAP')).toBe('');
  });

  it('an enemy the fall\'s own check would end is said to be about to give up, and that check ends it', () => {
    const g = fresh();
    take(g, ['Tokyo', 'Osaka', 'Nagoya'], 'USA');
    expect(g.nations.JAP.alive).toBe(true);
    // (as in the playtest: what it has lost has come to outweigh its will between two checks)
    g.nations.JAP.resilience = collapseScore(g, 'JAP') - 0.001;
    expect(will(g)).toBeLessThanOrEqual(0);
    const before = saveGame(g);
    expect(collapseTo(g, 'JAP', 'USA')).toBe('USA');
    const line = fallLine(g, 'USA', 'JAP');
    // (asking changes nothing)
    expect(saveGame(g)).toBe(before);
    expect(line).toBe(`Japan is about to give up without a treaty. Its capital is yours. ${pct(homeLost(g, 'JAP'))}% of its homeland is in enemy hands. It has no will to fight left, and gives up within the month unless its side wins ground back first. That needs no peace talks.`);
    checkCollapse(g, 'JAP', 'USA');
    expect(g.nations.JAP.alive).toBe(false);
  });

  it('an enemy with no will left whose capital stands free is said to stand, and stands', () => {
    const g = fresh();
    take(g, ['Sapporo'], 'USA');
    g.nations.JAP.resilience = collapseScore(g, 'JAP') / 2;
    expect(will(g)).toBeLessThan(0);
    expect(homeLost(g, 'JAP')).toBeLessThan(SIEGE.stand);
    expect(collapseTo(g, 'JAP', 'USA')).toBeNull();
    expect(fallLine(g, 'USA', 'JAP')).toBe(`Japan has no will to fight left. ${pct(homeLost(g, 'JAP'))}% of its homeland is in enemy hands. But a country whose capital is neither taken nor under siege gives up only once an enemy holds ${Math.round(SIEGE.stand * 100)}% of its homeland.`);
    checkCollapse(g, 'JAP', 'USA');
    expect(g.nations.JAP.alive).toBe(true);
  });

  it('where the siege\'s rules are not read nothing is said', () => {
    const g = fresh();
    take(g, ['Tokyo'], 'USA');
    delete g.flags.sieges;
    expect(fallLine(g, 'USA', 'JAP')).toBe('');
  });

  it('the room PEACE TALKS carries the line in green, one tone to a line', () => {
    const g = fresh();
    take(g, ['Tokyo'], 'USA');
    const line = fallLine(g, 'USA', 'JAP');
    TC.load(saveGame(g));
    const row = TC.page('peace')!.sections.flatMap((s) => s.rows).find((r) => r.nat === 'JAP')!;
    expect(row.lines).toContain(line);
    expect(row.tones).toHaveLength(row.lines.length);
    expect(row.tones![row.lines.indexOf(line)]).toBe('green');
  });

  it('an enemy near its end with whom there are no talks has its line in the room, alone, with nothing to ask', () => {
    const g = fresh();
    setWar(g, 'USA', 'GER');
    // (the talks read the wars with Japan in them: Germany has no card, and while it stands nothing is said of it)
    expect(parleyCard(g, 'GER')).toBeNull();
    expect(parleyFalls(g)).toEqual([]);
    expect(parleyView(g)!.falls).toEqual([]);
    take(g, ['Berlin'], 'USA');
    expect(g.nations.GER.alive).toBe(true);
    const line = fallLine(g, 'USA', 'GER');
    expect(line).toMatch(/^Germany gives up without a treaty once its will to fight is spent: about \d+% is left\. Its capital is yours\./);
    expect(parleyFalls(g)).toEqual([{ nat: 'GER', name: 'Germany', line, due: false }]);
    // (Japan's line stays on Japan's own card)
    take(g, ['Tokyo'], 'USA');
    expect(parleyFalls(g).map((f) => f.nat)).toEqual(['GER']);
    expect(parleyCard(g, 'JAP')!.fall).toBe(fallLine(g, 'USA', 'JAP'));
    TC.load(saveGame(g));
    const page = TC.page('peace')!;
    expect(page.sections.map((x) => x.heading)).toEqual([S.headWar, S.headFall]);
    const row = page.sections[1].rows[0];
    expect([row.nat, row.title, row.lines, row.tones, row.buttons]).toEqual(['GER', 'Germany', [line], ['green'], []]);
    // (nobody is about to give up, and Japan will not talk: the older headline)
    expect(page.headline).toBe(S.pageWont);
    expect(TC.view().todo.some((r) => / ABOUT TO GIVE UP$/.test(r.t))).toBe(false);
  });

  it('a player at war only with such enemies has the room, which says how a country gives up', () => {
    const g = fresh();
    setWar(g, 'USA', 'GER');
    // (peace with Japan: no war the talks read, and no truce)
    g.nations.USA.atWar = g.nations.USA.atWar.filter((x) => x === 'GER');
    for (const n of Object.values(g.nations)) if (n.id !== 'GER') n.atWar = n.atWar.filter((x) => x !== 'USA');
    expect(parleyHas(g)).toBe(false);
    expect(parleyView(g)).toBeNull();
    take(g, ['Berlin'], 'USA');
    expect(g.nations.GER.alive).toBe(true);
    expect(parleyHas(g)).toBe(true);
    const v = parleyView(g)!;
    expect([v.cards.length, v.truces.length, v.falls.map((f) => f.nat)]).toEqual([0, 0, ['GER']]);
    TC.load(saveGame(g));
    const page = TC.page('peace')!;
    expect(page.sections.map((x) => x.heading)).toEqual([S.headFall]);
    expect([page.headline, page.note]).toEqual([S.pageFallOnly, S.fallNote]);
    // (with the rule off there is no room, as before)
    setParley(g, false);
    expect([parleyHas(g), parleyFalls(g)]).toEqual([false, []]);
  });

  it('an enemy about to give up is the room\'s headline and one row of the chief\'s list', () => {
    const g = fresh();
    setWar(g, 'USA', 'GER');
    take(g, ['Berlin'], 'USA');
    expect(g.nations.GER.alive).toBe(true);
    g.nations.GER.resilience = collapseScore(g, 'GER') - 0.001;
    expect(collapseTo(g, 'GER', 'USA')).toBe('USA');
    const f = fallRead(g, 'USA', 'GER')!;
    expect(f.due).toBe(true);
    expect(f.line).toMatch(/^Germany is about to give up without a treaty\./);
    TC.load(saveGame(g));
    expect(TC.page('peace')!.headline).toBe('Germany is about to give up.');
    const rows = TC.view().todo.filter((r) => / ABOUT TO GIVE UP$/.test(r.t));
    expect(rows).toEqual([{ k: 'page:peace', t: 'GERMANY IS ABOUT TO GIVE UP', tip: f.line }]);
    // Japan too, on its own card: both are named, by number.
    take(g, ['Tokyo', 'Osaka', 'Nagoya'], 'USA');
    expect(g.nations.JAP.alive).toBe(true);
    g.nations.JAP.resilience = collapseScore(g, 'JAP') - 0.001;
    expect(parleyCard(g, 'JAP')!.fallDue).toBe(true);
    TC.load(saveGame(g));
    expect(TC.page('peace')!.headline).toBe('2 of your enemies are about to give up.');
    expect(TC.view().todo.filter((r) => / ABOUT TO GIVE UP$/.test(r.t)).map((r) => r.t)).toEqual(['2 ENEMIES ARE ABOUT TO GIVE UP']);
    // (an enemy that only stands near its end is no headline and no row)
    const h = fresh();
    take(h, ['Tokyo'], 'USA');
    expect(parleyCard(h, 'JAP')!.fallDue).toBeUndefined();
    TC.load(saveGame(h));
    expect(TC.page('peace')!.headline).toBe(S.pageWont);
    expect(TC.view().todo.some((r) => / ABOUT TO GIVE UP$/.test(r.t))).toBe(false);
  });

  it('the red line is the one the 3D game paints the bar of a power\'s will by', () => {
    const hud = readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Campaign/CampaignHUD.cpp', import.meta.url), 'utf8') as string;
    expect(hud).toContain(`Power.Will < ${PARLEY.fall.alarm}f ? Alarm : Ink`);
  });
});
