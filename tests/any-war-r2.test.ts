// Peace talks in every war (release 2; parley.ts, parley.json "every"; row anywar, act anywarrule). The talks of Peace
// by asking and the price of Peace at a price read only wars with Japan in them, or any war at Anything goes: a led
// Italy that stood alone against six great powers had no page for nineteen months (the late wars' playtest of 26
// December 2026). With the switch they read every war the player fights. What is pinned here: what the switch leaves
// alone (wars with Japan in them, a campaign with it off, the saved text after it has been on and off again), who signs
// with whom in the wars it adds, the truce a lesser ally stands in, and what war on such a one costs.
import { vi } from 'vitest';
// (the saves are of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { PARLEY, anyWarSet, signedFor, truceBars, truceLeft, wordHolds } from '../src/campaign/parley';
import { natIndex } from '../src/campaign/game';
import { loadGame } from '../src/campaign/save';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Any = Record<string, (...a: unknown[]) => any>;
const flags = globalThis as { TC_HOME_FRONT?: unknown; TC_BUILD_DOOR?: unknown; TC_HOLD_ORDER?: unknown };
beforeEach(() => { flags.TC_HOME_FRONT = 1; flags.TC_BUILD_DOOR = 1; flags.TC_HOLD_ORDER = 1; });
afterEach(() => { delete flags.TC_HOME_FRONT; delete flags.TC_BUILD_DOOR; delete flags.TC_HOLD_ORDER; });
const TC = (): Any => (globalThis as unknown as { TC: Any }).TC;
const DIR = '../unreal/TheaterCommand/Tools/pacific_run/';
const SRC = '../unreal/TheaterCommand/Source/TheaterCommand/';
const read = (path: string): string => readFileSync(new URL(path, import.meta.url), 'utf8') as string;
const SHIP: string[] = [], ROWS = new Map<string, boolean>();
for (const m of read(`${SRC}Release2Ship.cpp`).matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) { ROWS.set(m[2], m[3] === 'true'); if (m[3] === 'true') SHIP.push(m[2]); }
/** Loads a saved war as the 3D game does; `any` turns this rule's switch as the test wants it, whatever the save and the ship list say. */
function load(name: string, any: boolean): void {
  TC().load(gunzipSync(readFileSync(new URL(`${DIR}saves/${name}.json.gz`, import.meta.url))).toString());
  TC().r2Ship(SHIP.filter((a) => a !== 'anywarrule'));
  TC().act(`anywarrule:${any ? 'on' : 'off'}`);
}
const game = () => loadGame(TC().save().text)!;
interface Entry { nat: string; title: string; lines: string[]; buttons: { label: string; act: string; tip: string }[] }
interface Page { ok?: boolean; headline: string; sections: { heading: string; rows: Entry[] }[] }
const page = (): Page => TC().page('peace') as Page;
const block = (heading: string): Entry[] => page().sections?.find((s) => s.heading === heading)?.rows ?? [];
const led = (g: ReturnType<typeof game>): string[] => Object.keys(g.flags).filter((k) => k.startsWith('parley:led:')).map((k) => `${k.slice(11)}=${Object.keys(g.nations)[g.flags[k]]}`).sort();

describe('Peace talks in every war: what the switch leaves alone', () => {
  it('has a row in the ship list, a place on the Options shelf THIS WAR, and its words', () => {
    expect(ROWS.has('anywarrule')).toBe(true);
    expect(read(`${SRC}Campaign/CampaignOptionShelves.h`)).toContain('{ TEXT("anywarrule"), TEXT("war") }');
    expect(read(`${SRC}Campaign/CampaignSession.cpp`)).toContain('Object->TryGetBoolField(TEXT("anyWar"), Out.bAnyWar);');
    expect(read(`${SRC}Campaign/CampaignView.h`)).toContain('bool bAnyWar = false;');
    const hud = read(`${SRC}Campaign/CampaignPlayerController.cpp`);
    expect(hud).toContain('Add(TEXT("anywarrule"), TEXT("Peace talks in every war"),');
    expect(hud).toContain('Id == TEXT("anywarrule") ||');
    expect(hud).toContain('Id == TEXT("anywarrule") ? Now.bAnyWar :');
    expect(PARLEY.every.near).toBe(1.5);
    for (const t of Object.values(PARLEY.every.says)) expect(t, t).not.toMatch(/anywar|\bflag|undefined|NaN/);
  });

  it('a war with Japan in it reads the same with the switch on, word for word', () => {
    load('jap-1944-06-manchuria-falling', false);
    const off = JSON.stringify(page());
    expect(block('AT WAR WITH YOU').map((r) => r.title)).toEqual(['The Soviet Union', 'China', 'Britain', 'America', 'France', 'Belgium', 'Luxembourg', 'The Netherlands', 'Denmark', 'Nepal']);
    const said = TC().act('anywarrule:on') as { ok: boolean; note: string };
    expect(said).toMatchObject({ ok: true, note: PARLEY.every.says.on });
    expect([anyWarSet(game()), TC().view().anyWar]).toEqual([true, true]);
    expect(JSON.stringify(page())).toBe(off);
  });

  it('America at war with Japan, Germany and Italy: Japan\'s entry is the same, and Germany and Italy are added', () => {
    load('usa-1943-09-fleet-front', false);
    expect(block('AT WAR WITH YOU').map((r) => r.title)).toEqual(['Japan']);
    const japan = JSON.stringify(block('AT WAR WITH YOU')[0]);
    TC().act('anywarrule:on');
    expect(block('AT WAR WITH YOU').map((r) => r.title)).toEqual(['Germany', 'Japan', 'Italy']);
    expect(JSON.stringify(block('AT WAR WITH YOU').find((r) => r.title === 'Japan'))).toBe(japan);
  });

  it('switched off, a war without Japan has no room, and the saved text is the same after the switch has been on and off again', () => {
    load('ita-1944-07-italy-alone', false);
    expect([anyWarSet(game()), TC().view().anyWar]).toEqual([false, false]);
    expect(page()).toEqual({ ok: false });
    const off = TC().save().text as string;
    TC().act('anywarrule:on');
    expect(block('AT WAR WITH YOU').map((r) => r.title)).toEqual(['The Soviet Union', 'Britain', 'America', 'France']);
    expect(TC().save().text).not.toBe(off);
    const said = TC().act('anywarrule:off') as { ok: boolean; note: string };
    expect(said).toMatchObject({ ok: true, note: PARLEY.every.says.off });
    expect(TC().save().text).toBe(off);
  });
});

describe('Peace talks in every war: who signs with whom', () => {
  it('Italy pays Britain: the dominions answer to Britain as before, Nepal stands in Britain\'s truce, and nobody else leaves the war', () => {
    load('ita-1944-07-italy-alone', true);
    const before = game();
    expect(before.nations.ITA.atWar).toEqual(['UK', 'CAN', 'SAF', 'NEP', 'AUS', 'NZL', 'USA', 'FRA', 'BEL', 'NED', 'LUX', 'SOV']);
    // (Siam fights Britain beside Japan: it is no part of Italy's side, and its war goes on)
    expect(before.nations.THA.atWar).toContain('UK');
    expect((TC().act('parley:price:UK') as { ok: boolean }).ok).toBe(true);
    const g = game();
    expect(g.nations.ITA.atWar).toEqual(['USA', 'FRA', 'BEL', 'NED', 'LUX', 'SOV']);
    expect(g.nations.THA.atWar).toContain('UK');
    expect(g.flags['parley:truce:ITA:UK']).toBe(g.turn);
    expect(Object.keys(g.flags).filter((k) => k.startsWith('parley:truce:'))).toEqual(['parley:truce:ITA:UK']);
    expect(led(g)).toEqual(['NEP:ITA=UK']);
    expect(g.flags['parley:led:NEP:ITA']).toBe(natIndex(g, 'UK'));
    expect([truceLeft(g, 'ITA', 'UK'), truceLeft(g, 'ITA', 'NEP'), truceLeft(g, 'NEP', 'ITA')]).toEqual([24, 24, 24]);
    expect(['UK', 'CAN', 'SAF', 'AUS', 'NZL', 'NEP'].map((n) => truceBars(g, 'ITA', n) && truceBars(g, n, 'ITA'))).toEqual([true, true, true, true, true, true]);
    expect(['USA', 'FRA', 'BEL', 'SOV'].map((n) => truceBars(g, 'ITA', n))).toEqual([false, false, false, false]);
    expect([signedFor(g, 'ITA', 'NEP'), signedFor(g, 'ITA', 'UK'), signedFor(g, 'ITA', 'CAN')]).toEqual(['UK', null, null]);
  });

  it('the Soviet Union pays Germany: Romania, Hungary and Slovakia sign with Germany, and Italy fights on', () => {
    load('sov-1944-01-war-in-the-west', true);
    expect(block('AT WAR WITH YOU').map((r) => r.title)).toEqual(['Germany', 'Italy']);
    expect((TC().act('parley:price:GER') as { ok: boolean }).ok).toBe(true);
    const g = game();
    expect(g.nations.SOV.atWar).toEqual(['ITA']);
    for (const n of ['ROM', 'HUN', 'SVK', 'GER']) expect(g.nations[n].atWar, n).not.toContain('SOV');
    expect(g.nations.ITA.atWar).toContain('SOV');
    expect(Object.keys(g.flags).filter((k) => k.startsWith('parley:truce:'))).toEqual(['parley:truce:GER:SOV']);
    // (its own lesser allies at war with Germany, Iraq and Liberia, signed with the Soviet Union)
    expect(led(g)).toEqual(['HUN:SOV=GER', 'IRQ:GER=SOV', 'LBR:GER=SOV', 'ROM:SOV=GER', 'SVK:SOV=GER']);
    expect(['ROM', 'HUN', 'SVK'].map((n) => [truceLeft(g, 'SOV', n), truceBars(g, n, 'SOV'), signedFor(g, 'SOV', n)])).toEqual([[24, true, 'GER'], [24, true, 'GER'], [24, true, 'GER']]);
    expect([truceBars(g, 'GER', 'IRQ'), truceBars(g, 'IRQ', 'GER')]).toEqual([true, true]);
    // (a month on nobody has gone to war again, and the count has run a month)
    TC().endMonth();
    const then = game();
    expect(then.nations.SOV.atWar).toEqual(['ITA']);
    expect([truceLeft(then, 'SOV', 'GER'), truceLeft(then, 'SOV', 'ROM')]).toEqual([23, 23]);
  });

  it('war on a lesser ally that signed along is war on the great power it signed with: the card says so first, and it is so', () => {
    load('sov-1944-01-war-in-the-west', true);
    TC().act('parley:price:GER');
    let g = game();
    expect(wordHolds(g, 'SOV', 'ROM')).toEqual(['GER']);
    expect(wordHolds(g, 'SOV', 'GER')).toEqual([]);
    const plan = TC().warPlan('ROM') as { ok: boolean; lines: string[] };
    const line = plan.lines.find((l) => l.startsWith('You are in a truce with Romania'))!;
    expect(line).toBe('You are in a truce with Romania, with 24 of its 24 months left. Declaring war ends it. And no enemy signs a peace with you for 12 months after it. Romania signed its peace with you beside Germany: make war on it, and Germany is at war with you again the same day, with 88 divisions.');
    expect((TC().declare('ROM') as { ok: boolean }).ok).toBe(true);
    g = game();
    expect(g.nations.SOV.atWar).toEqual(['ITA', 'ROM', 'GER']);
    expect(g.flags['parley:truce:GER:SOV']).toBeUndefined();
    expect(g.flags['cede:paid:GER:SOV']).toBeUndefined();
    expect(g.flags['parley:broke:SOV']).toBe(g.turn);
    const news = g.headlines.filter((h) => h.turn === g.turn).map((h) => `${h.head ?? ''}|${h.text}`);
    expect(news).toContain('The truce is broken|The Soviet Union breaks its truce with Romania.');
    expect(news).toContain('Germany takes you at your word no longer|The Soviet Union makes war on Romania, which signed its peace beside Germany. Germany holds its own truce broken with it, and they are at war again.');
    // (Hungary and Slovakia stood in the same truce: it is gone, and nothing bars their war any more)
    expect([truceBars(g, 'HUN', 'SOV'), truceBars(g, 'SVK', 'SOV'), truceLeft(g, 'SOV', 'HUN')]).toEqual([false, false, 0]);
    TC().endMonth();
    expect(led(game())).toEqual([]);
  });
});
