// The Mac's picture steps of a rival's demand at Anything goes (Tools/pacific_run/anything-rival.steps.txt): every
// sentence that file tells the Mac's reader to look for is asked of the rules here, on the five saved games that lie
// gzipped beside it, loaded as the 3D game loads them (the ship list's ON rows), so that a change of words, or a rules
// change that moves a scene, is seen here before a Mac run is read against a stale file.
import { vi } from 'vitest';
// (the saves are of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { loadGame } from '../src/campaign/save';
import { noScript } from '../src/campaign/noscript';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Any = Record<string, (...a: unknown[]) => any>;
// (the 3D game sets these three before it loads the rules, CampaignSession.cpp)
const flags = globalThis as { TC_HOME_FRONT?: unknown; TC_BUILD_DOOR?: unknown; TC_HOLD_ORDER?: unknown };
beforeEach(() => { flags.TC_HOME_FRONT = 1; flags.TC_BUILD_DOOR = 1; flags.TC_HOLD_ORDER = 1; });
afterEach(() => { delete flags.TC_HOME_FRONT; delete flags.TC_BUILD_DOOR; delete flags.TC_HOLD_ORDER; });
const TC = (): Any => (globalThis as unknown as { TC: Any }).TC;
const DIR = '../unreal/TheaterCommand/Tools/pacific_run/';
const read = (path: string): string => readFileSync(new URL(path, import.meta.url), 'utf8') as string;
const steps = read(`${DIR}anything-rival.steps.txt`);
const orders = steps.split('\n').filter((l) => l && !l.startsWith('#'));
const plain = (t: string): string => t.replace(/\s+/g, ' ');
const notes = plain(steps.split('\n').filter((l) => l.startsWith('#')).map((l) => l.slice(1).trim()).join(' '));
const says = (sentence: string): void => { expect(notes).toContain(plain(sentence)); };
const SHIP: string[] = [];
for (const m of read('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp').matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
function load(name: string): void {
  expect(orders).toContain(`load\t${name}.json\tdoes`);
  TC().load(gunzipSync(readFileSync(new URL(`${DIR}saves/${name}.json.gz`, import.meta.url))).toString());
  TC().r2Ship(SHIP);
}
interface Todo { k: string; t: string; tip: string; tone?: number }
const todo = (): Todo[] => TC().view().todo;
/** A to-do row by its words, as the step's press finds it: on the screen (the first five) and named by a step. */
function row(words: string, pressed = true): Todo {
  if (pressed) expect(orders).toContain(`press\t${words}`);
  const at = todo().findIndex((r) => r.t === words);
  expect([words, at >= 0 && at < 5]).toEqual([words, true]);
  return todo()[at];
}
interface Button { label: string; act: string; ok: boolean }
interface Row { title: string; lines: string[]; buttons: Button[] }
interface Page { title: string; headline: string; note: string; top: Button[]; sections: { heading: string; rows: Row[] }[] }
/** The button of a page that carries these words and no more, as the step's press finds it. */
function press(page: Page, words: string): string {
  expect(orders).toContain(`press\t${words}\tdoes`);
  const all = [...page.top, ...page.sections.flatMap((s) => s.rows.flatMap((r) => r.buttons))].filter((b) => b.label === words);
  expect([words, all.length > 0, all[0]?.ok]).toEqual([words, true, true]);
  return TC().act(all[0].act).note;
}
const game = () => loadGame(TC().save().text)!;
const month = (): void => { expect(TC().view().round.bright).toBe(0); TC().endMonth(); };

describe('the picture steps of a rival\'s demand say what the rules give', () => {
  const japan = (p: Page): Row => p.sections.flatMap((s) => s.rows).find((x) => x.title === 'Japan')!;
  const attu = () => game().regions.find((x) => x.name === 'Attu')!;

  // (Each case has a limit of its own: with other work on the machine the first ran out of the default one on the
  // update manager's test build of 25 December 2026.)
  it('loads its five saved games as written, at Anything goes with the rival\'s demand on', () => {
    expect(orders.filter((l) => /^(start|load)\t/.test(l))).toEqual([
      'load\tusa-1939-12-japan-demands-attu.json\tdoes', 'load\tusa-1940-01-japan-held-off-at-attu.json\tdoes',
      'load\tusa-1940-02-japan-sails-for-attu.json\tdoes', 'load\tusa-1940-03-japan-offers-peace.json\tdoes',
      'load\tusa-1940-04-japan-last-month.json\tdoes']);
    expect(orders).toHaveLength(22);
    says('ONE launch, 22 steps');
    expect(SHIP).toContain('noscriptrule');
    expect(SHIP).toContain('rivalrule');
    load('usa-1939-12-japan-demands-attu');
    const g = game();
    expect([g.human, g.flags.hist, noScript(g), g.seed, g.flags.rival]).toEqual(['USA', 5, true, 31, 1]);
    says('America seed 31, history stop 5');
    // (the switch the Options steps look for, on the shelf the noon steps open)
    expect(orders).toContain('press\tCOMPUTER COUNTRIES');
    expect(read('../unreal/TheaterCommand/Source/TheaterCommand/Campaign/CampaignPlayerController.cpp')).toContain('Add(TEXT("rivalrule"), TEXT("A rival\'s demand")');
    says('the switch "A rival\'s demand" reads ON');
  }, 300_000);

  it('America, December 1939: the demand on the list, and the row that turns red', () => {
    load('usa-1939-12-japan-demands-attu');
    expect(TC().view().date).toBe('December 1939');
    let r = row('JAPAN DEMANDS ATTU');
    expect([todo()[0].t, r.tone, r.k]).toEqual(['JAPAN DEMANDS ATTU', 1, `goto:${attu().id}`]);
    says(`"${r.tip}"`);
    expect(game().corps.filter((c) => !c.dead && c.reg === attu().id)).toHaveLength(0);
    says('with no corps on it');
    month();
    expect([TC().view().date, game().nations.USA.atWar]).toEqual(['January 1940', []]);
    says('January 1940, no ERROR, no war');
    r = row('JAPAN DEMANDS ATTU');
    expect([todo()[0].t, r.tone]).toEqual(['JAPAN DEMANDS ATTU', 2]);
    says(`"${r.tip.slice(0, r.tip.lastIndexOf(' A press'))}"`);
  }, 300_000);

  it('January 1940, answered: one division on Attu holds Japan off', () => {
    load('usa-1940-01-japan-held-off-at-attu');
    const g = game();
    const there = g.corps.filter((c) => c.nat === 'USA' && !c.dead && c.reg === attu().id);
    expect([TC().view().date, there.map((c) => c.name), there.reduce((n, c) => n + c.divs, 0), g.nations.USA.atWar]).toEqual(['January 1940', ['Fourth Army'], 1, []]);
    says('Fourth Army, one division, was shipped from San Francisco to Attu in December');
    says('where Fourth Army stands');
    let r = row('JAPAN IS HELD OFF AT ATTU');
    expect([todo()[0].t, r.tone ?? 0, r.k]).toEqual(['JAPAN IS HELD OFF AT ATTU', 0, `goto:${attu().id}`]);
    says(`"${r.tip}"`);
    month();
    expect([TC().view().date, game().nations.USA.atWar]).toEqual(['February 1940', []]);
    says('February 1940, no ERROR, no war');
    r = row('JAPAN IS HELD OFF AT ATTU', false);
    expect(r.tip).toContain('it lets the demand rest in 2 months');
    says('"it lets the demand rest in 2 months"');
  }, 300_000);

  it('February 1940, never answered: Japan is at war for Attu and lands the month after', () => {
    load('usa-1940-02-japan-sails-for-attu');
    expect([TC().view().date, game().nations.USA.atWar, attu().ctrl]).toEqual(['February 1940', ['JAP'], 'USA']);
    const r = row('JAPAN SAILS FOR ATTU');
    expect([todo()[0].t, r.tone, r.k]).toEqual(['JAPAN SAILS FOR ATTU', 2, `goto:${attu().id}`]);
    says(`"${r.tip}"`);
    expect(TC().view().round.bright).toBe(0);
    const e = TC().endMonth() as { month: { lead: { headline: string }; bands: { text: string }[] } };
    expect([TC().view().date, game().nations.USA.atWar, attu().ctrl]).toEqual(['March 1940', ['JAP'], 'JAP']);
    says('March 1940, no ERROR');
    says(`The month card leads with "${e.month.lead.headline}"`);
    expect(e.month.bands.map((b) => b.text)).toContain('Japan offers peace');
    says('carries the band "Japan offers peace"');
    expect(todo().slice(0, 2).map((x) => x.t)).toEqual(['NEXT AIM: A FOOTHOLD IN FORMOSA', 'JAPAN OFFERS PEACE']);
    // (The coast watch reports real sailings is on in the ship list too. Japan came for Attu alone and lands nowhere
    // else while it fights him alone, parley.ts rivalShut: the watch calls no other shore open, and writes no card.
    // The long check of 25 December 2026 had it call six.)
    expect(SHIP).toContain('truewatchrule');
    expect(todo().some((x) => /CAN SAIL FOR/.test(x.t))).toBe(false);
    expect(e.month.bands.some((b) => /coast watch/i.test(b.text))).toBe(false);
    says('no row and no card of the coast watch');
    says('the row JAPAN OFFERS PEACE (second, under NEXT AIM: A FOOTHOLD IN FORMOSA)');
  }, 300_000);

  it('March 1940: Attu is lost and Japan offers peace for it alone', () => {
    load('usa-1940-03-japan-offers-peace');
    expect([TC().view().date, game().nations.USA.atWar, attu().ctrl]).toEqual(['March 1940', ['JAP'], 'JAP']);
    const r = row('JAPAN OFFERS PEACE');
    expect([r.tone ?? 0, r.k]).toEqual([0, 'page:peace']);
    says(`"${r.tip}"`);
    const p = TC().page('peace') as Page;
    expect(p.title).toBe('PEACE TALKS');
    says(`Headline "${p.headline}"`);
    const j = japan(p);
    says(`Under Japan: "${j.lines[j.lines.length - 3]}" and "${j.lines[j.lines.length - 2]}"`);
    // (what the peace costs in money, said before he signs: warpurse.ts peacePurse)
    expect(j.lines[j.lines.length - 1]).toMatch(/^It would end your last war: your industry goes back to half speed, about [\d,]+ a month less\.$/);
    says(`then in amber "${j.lines[j.lines.length - 1]}"`);
    expect(j.buttons.map((b) => [b.label, b.ok])).toEqual([['ACCEPT', true]]);
    // (The room's note grows with the rules that are on: with "Peace at a price" in the ship list it goes on after the
    // rival's own sentence, so the walk quotes the sentence the note really ends on.)
    expect(p.note).toContain('And once it holds more of yours than it demanded, it no longer signs for that ground alone, nor stops for it again: the war then ends as any other does.');
    says(`it ends "${p.note.slice(p.note.lastIndexOf('. ', p.note.length - 3) + 2)}"`);
  }, 300_000);

  it('April 1940: the last month its army stands still is red and says what comes, and ACCEPT ends it', () => {
    load('usa-1940-04-japan-last-month');
    expect([TC().view().date, game().nations.USA.atWar]).toEqual(['April 1940', ['JAP']]);
    const r = row('JAPAN OFFERS PEACE');
    expect([todo()[0].t, r.tone, r.k]).toEqual(['JAPAN OFFERS PEACE', 2, 'page:peace']);
    says(`"${r.tip}"`);
    let p = TC().page('peace') as Page;
    const warns = japan(p).lines[japan(p).lines.length - 3];
    expect(r.tip).toContain(warns.slice(warns.indexOf('Its army goes no further')));
    says(`"${warns.slice(warns.indexOf('Its army goes no further'))}"`);
    says(`"${press(p, 'ACCEPT')}"`);
    expect(orders.filter((l) => l === 'open-page\tpeace')).toHaveLength(1);
    p = TC().page('peace') as Page;
    says(`"${p.headline}", and "${japan(p).lines[0]}"`);
    month();
    expect([TC().view().date, game().nations.USA.atWar, attu().ctrl]).toEqual(['May 1940', [], 'JAP']);
    says('May 1940, no ERROR, America at peace, Attu in Japan\'s colour on the map');
  }, 300_000);
});
