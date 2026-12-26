// The Mac's picture steps of the neighbour's demand at Anything goes (Tools/pacific_run/anything-demand.steps.txt): every
// sentence that file tells the Mac's reader to look for is asked of the rules here, on the four saved games that lie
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
const steps = read(`${DIR}anything-demand.steps.txt`);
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
const border = (): Row[] => { expect(orders).toContain('open-page\tabroad'); return (TC().page('abroad') as Page).sections.find((s) => s.heading === 'THE BORDER WATCH')!.rows; };
/** The button of a page that carries these words and no more, as the step's press finds it. */
function press(page: Page, words: string): string {
  expect(orders).toContain(`press\t${words}\tdoes`);
  const all = [...page.top, ...page.sections.flatMap((s) => s.rows.flatMap((r) => r.buttons))].filter((b) => b.label === words);
  expect([words, all.length > 0, all[0]?.ok]).toEqual([words, true, true]);
  return TC().act(all[0].act).note;
}
const game = () => loadGame(TC().save().text)!;
const month = (): void => { expect(TC().view().round.bright).toBe(0); TC().endMonth(); };

describe('the picture steps of the neighbour\'s demand say what the rules give', () => {
  it('loads its four saved games as written, at Anything goes with the sandbox on', () => {
    expect(orders.filter((l) => /^(start|load)\t/.test(l))).toEqual([
      'load\tbol-1939-11-argentina-demands.json\tdoes', 'load\tbol-1939-11-argentina-held-off.json\tdoes',
      'load\tbol-1940-02-argentina-offers-peace.json\tdoes', 'load\tswe-1940-05-finland-hands-full.json\tdoes']);
    expect(orders).toHaveLength(22);
    says('ONE launch, 22 steps');
    expect(SHIP).toContain('noscriptrule');
    expect(SHIP).toContain('borderwatchrule');
    load('bol-1939-11-argentina-demands');
    const g = game();
    expect([g.human, g.flags.hist, noScript(g), g.seed]).toEqual(['BOL', 5, true, 21]);
    says('Bolivia seed 21, Sweden seed 22');
  });

  it('Bolivia, November 1939: the demand on the list, the watch, and the row that turns red', () => {
    load('bol-1939-11-argentina-demands');
    expect(TC().view().date).toBe('November 1939');
    let r = row('ARGENTINA DEMANDS TARIJA');
    expect([todo()[0].t, r.tone, r.k]).toEqual(['ARGENTINA DEMANDS TARIJA', 1, 'page:abroad']);
    says(`"${r.tip}"`);
    let b = border();
    says(`"${b[0].title}", then the entry "${b[1].title}" with "${b[1].lines[0]}"`);
    expect(r.tip).toContain(b[1].lines[1]);
    says(`"${press(TC().page('abroad') as Page, 'KEEP A WATCH')}"`);
    b = border();
    says(`"${b[0].title}", and Argentina's entry now reads "${b[1].lines[0]}" and "${b[1].lines[1]}"`);
    r = row('ARGENTINA DEMANDS TARIJA');
    expect(r.k).toBe(`goto:${game().regions.find((x) => x.name === 'Tarija')!.id}`);
    says(`("${r.tip.slice(r.tip.lastIndexOf('A press'))}")`);
    month();
    expect([TC().view().date, game().nations.BOL.atWar]).toEqual(['December 1939', []]);
    says('December 1939, no ERROR, no war');
    r = row('ARGENTINA DEMANDS TARIJA');
    expect([todo()[0].t, r.tone]).toEqual(['ARGENTINA DEMANDS TARIJA', 2]);
    says(`"${r.tip.slice(0, r.tip.lastIndexOf(' A press'))}"`);
  });

  it('the same month answered: a watch and seven divisions at Tarija hold Argentina off', () => {
    load('bol-1939-11-argentina-held-off');
    const g = game(); const at = g.regions.find((x) => x.name === 'Tarija')!;
    const there = g.corps.filter((c) => c.nat === 'BOL' && !c.dead && c.reg === at.id);
    expect([there.map((c) => c.name), there.reduce((n, c) => n + c.divs, 0), g.corps.filter((c) => c.nat === 'BOL' && !c.dead).reduce((n, c) => n + c.divs, 0)])
      .toEqual([['Southern divisions', 'XI Corps', 'XIII Corps'], 7, 11]);
    says('a watch kept and 7 of Bolivia\'s 11 divisions marched to Tarija');
    says(`where three corps stand (${there.map((c) => c.name).join(', ')})`);
    let r = row('ARGENTINA IS HELD OFF AT TARIJA');
    expect([r.tone ?? 0, r.k]).toEqual([0, `goto:${at.id}`]);
    says(`"${r.tip}"`);
    const b = border();
    says(`"${b[0].title}", "${b[0].lines[0]}", and Argentina's entry: "${b[1].lines[0]}" and "${b[1].lines[1]}"`);
    month();
    expect([TC().view().date, game().nations.BOL.atWar]).toEqual(['December 1939', []]);
    r = row('ARGENTINA IS HELD OFF AT TARIJA', false);
    expect(r.tip).toContain('it lets the demand rest in 3 months');
    says('"it lets the demand rest in 3 months"');
  });

  it('Bolivia, February 1940, never answered: Tarija taken, peace offered and made', () => {
    load('bol-1940-02-argentina-offers-peace');
    expect([TC().view().date, game().nations.BOL.atWar]).toEqual(['February 1940', ['ARG']]);
    const alarm = (TC().view().alarms as { case: string; lines: string[] }[])[0];
    expect(alarm.case).toBe('taken');
    says(`The alarm: "${alarm.lines[0]}" and "${alarm.lines[1]}"`);
    const r = row('ARGENTINA OFFERS PEACE');
    expect([todo()[0].t, r.k]).toEqual(['ARGENTINA OFFERS PEACE', 'page:peace']);
    says(`"${r.tip}"`);
    let p = TC().page('peace') as Page;
    expect(p.title).toBe('PEACE TALKS');
    says(`Headline "${p.headline}"`);
    const arg = p.sections.flatMap((s) => s.rows).find((x) => x.title === 'Argentina')!;
    says(`Under Argentina: "${arg.lines[arg.lines.length - 3]}" and "${arg.lines[arg.lines.length - 2]}"`);
    // (what the peace costs in money, said before he signs: warpurse.ts peacePurse)
    expect(arg.lines[arg.lines.length - 1]).toMatch(/^It would end your last war: your industry goes back to half speed, about [\d,]+ a month less\.$/);
    says(`then in amber "${arg.lines[arg.lines.length - 1]}"`);
    says(`"${press(p, 'ACCEPT')}"`);
    expect(orders.filter((l) => l === 'open-page\tpeace')).toHaveLength(1);
    p = TC().page('peace') as Page;
    says(`"${p.headline}", and "${p.sections.flatMap((s) => s.rows).find((x) => x.title === 'Argentina')!.lines[0]}"`);
    month();
    const g = game();
    expect([TC().view().date, g.nations.BOL.atWar, g.regions.find((x) => x.name === 'Tarija')!.ctrl]).toEqual(['March 1940', [], 'ARG']);
    says('March 1940, no ERROR, Bolivia at peace, Tarija in Argentina\'s colour on the map');
  });

  it('Sweden, May 1940: a neighbour at war with somebody else has its hands full', () => {
    load('swe-1940-05-finland-hands-full');
    const g = game();
    expect([TC().view().date, g.human, g.nations.SWE.atWar, g.nations.FIN.atWar]).toEqual(['May 1940', 'SWE', [], ['GER']]);
    const r = row('FINLAND HAS ITS HANDS FULL', false);
    says(`The row: ${r.t}. Its hover: "${r.tip}"`);
    const b = border();
    says(`"${b[0].title}", and the entry "${b[1].title}" with "${b[1].lines[0]}" and "${b[1].lines[1]}"`);
    const at = g.regions.find((x) => x.name === 'Norrbotten')!;
    expect(g.corps.filter((c) => c.nat === 'SWE' && !c.dead && c.reg === at.id).reduce((n, c) => n + c.divs, 0)).toBeGreaterThanOrEqual(5);
  });
});
