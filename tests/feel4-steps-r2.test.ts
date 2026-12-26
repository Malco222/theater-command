// The picture steps of the campaign's fourth round (Tools/map_feel/feel4.steps.txt): every sentence that file tells the
// Mac's reader to look for is asked of the rules here, on the saved wars that lie beside it, so that a change of words, or
// a rules change that moves a scene, is seen here before a Mac run is read against a stale file.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { loadGame } from '../src/campaign/save';
import type { Corps, Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Any = Record<string, (...a: unknown[]) => any>;
// (the 3D game sets these three before it loads the rules, CampaignSession.cpp)
const flags = globalThis as { TC_HOME_FRONT?: unknown; TC_BUILD_DOOR?: unknown; TC_HOLD_ORDER?: unknown };
beforeEach(() => { flags.TC_HOME_FRONT = 1; flags.TC_BUILD_DOOR = 1; flags.TC_HOLD_ORDER = 1; });
afterEach(() => { delete flags.TC_HOME_FRONT; delete flags.TC_BUILD_DOOR; delete flags.TC_HOLD_ORDER; });
const TC = (): Any => (globalThis as unknown as { TC: Any }).TC;
const read = (path: string): string => readFileSync(new URL(path, import.meta.url), 'utf8') as string;
const steps = read('../unreal/TheaterCommand/Tools/map_feel/feel4.steps.txt');
const notes = steps.split('\n').filter((l) => l.startsWith('#')).map((l) => l.slice(1).trim()).join(' ').replace(/\s+/g, ' ');
const says = (sentence: string): void => { expect(notes).toContain(sentence.replace(/\s+/g, ' ')); };
const SHIP: string[] = [];
for (const m of read('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp').matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
function load(name: string): void { TC().load(read(`../unreal/TheaterCommand/Tools/map_feel/${name}.save.json`)); TC().r2Ship(SHIP); }

describe('the fourth round\'s picture steps say what the rules give', () => {
  it('starts its two scenes as written', () => {
    const lines = steps.split('\n').filter((l) => l && !l.startsWith('#'));
    expect(lines.filter((l) => /^(start|load)\t/.test(l))).toEqual(['load\tfeel4-ger-dec1941.save.json', 'load\tfeel3-uk-nov1940.save.json']);
    expect(lines).toHaveLength(12);
  });

  it('Germany, December 1941: the oil row leads, its page says what helps most, and the month\'s card has one row a place', () => {
    load('feel4-ger-dec1941');
    const v = TC().view();
    expect([v.date, v.round.bright]).toEqual(['December 1941', 10]);
    expect([v.todo[0].t, v.todo[0].k, v.todo[0].tone]).toEqual(['OIL RUNS OUT IN 1 MONTH', 'page:oil', 1]);
    expect(steps.split('\n')).toContain(`press\t${v.todo[0].t}`);
    const oil = TC().page('oil');
    expect([oil.title, oil.headline]).toEqual(['OIL', 'Enough for 1.7 months at this rate: empty in February 1942']);
    says(`"${oil.headline}"`);
    expect(oil.note.split('\n')).toHaveLength(3);
    for (const line of oil.note.split('\n')) says(`"${line}"`);
    expect(oil.top.map((b: { label: string }) => b.label)).toEqual(['SUPPLIES']);
    expect(oil.sections.map((s: { heading: string }) => s.heading.replace(/ +/g, ' '))).toEqual(['WHAT YOU CAN DO', 'YOUR FLEETS AT SEA', 'COMES IN EACH MONTH \u00B7 14', 'GOES OUT EACH MONTH \u00B7 39.1']);
    says('the block YOUR FLEETS AT SEA');
    says('COMES IN EACH MONTH \u00B7 14 and GOES OUT EACH MONTH \u00B7 39.1');
    const first = oil.sections[0].rows[0];
    says(`"${first.title.replace(/\s+/g, ' ')}", "${first.lines[0]}", with a button ${first.buttons[0].label}`);
    expect(first.buttons.map((b: { act: string; ok: boolean }) => [b.act, b.ok])).toEqual([['open:research', true]]);
    const supplies = TC().page('supplies');
    expect([supplies.title, supplies.headline, supplies.top[0].label]).toEqual(['SUPPLIES', 'The stock is growing', 'OIL']);
    const out = TC().endMonth();
    expect(out.view.date).toBe('January 1942');
    expect([out.month.lead.headline, out.month.lead.stamp, out.month.lead.line]).toEqual(['Bukovina is lost', 'LOST', 'The front falls back.']);
    says(`"${out.month.lead.headline}"`); says(`"${out.month.lead.line}"`);
    const rows = out.month.rows as { place: string; tag: string; text: string }[];
    for (const place of ['Polesie', 'Vinnitsa']) expect(rows.filter((r) => r.place === place && r.tag === 'LOST').map((r) => r.text)).toEqual(['The line broke and the province is lost.']);
    expect(rows.some((r) => r.place === 'Bukovina')).toBe(false);
    expect(new Set(rows.map((r) => `${r.place}|${r.tag}|${r.text}`)).size).toBe(rows.length);
    // (Since the seventh round his air staff's raids on troops at three places are one row; the two on towns stay a row each.)
    expect(rows.some((r) => r.text === '225 bombers broke down its defences as January opened.')).toBe(true);
    expect(rows.filter((r) => r.place === 'Three provinces').map((r) => r.text)).toEqual(['Their bombers hit factories in Lille, Bordeaux and Brussels.', 'Your bombers struck the troops in Debrecen, Vinnitsa and Polesie.']);
    expect([out.view.todo[0].t, out.view.todo[0].tone]).toEqual(['OIL RUNS OUT THIS MONTH', 1]);
    says(out.view.todo[0].t);
  }, 120000);

  it('Britain, November 1940: BY SEA from Palestine says what is left behind, on the tray and on the landing\'s card', () => {
    load('feel3-uk-nov1940');
    const g = loadGame(TC().save().text) as Game, from = g.byName.Palestine;
    const army = from.units.filter((c: Corps) => c.nat === 'UK' && !c.dead);
    expect(army.map((c) => c.name)).toEqual(['Palestine garrison']);
    const ids = army.map((c) => c.id), rhodes = g.byName.Rhodes.id;
    expect(TC().seaReach(ids).beaches).toContain(rhodes);
    says(`"${TC().gateLeft(ids).line}"`);
    const card = TC().landingPlan(ids, rhodes);
    expect([card.ok, card.verdict, card.underTone]).toEqual([true, 'This landing will fail', 'amber']);
    says(`"${card.verdict}"`);
    const left = (card.under as string).split('\n').filter((l) => l.startsWith('This takes the last real unit'));
    expect(left).toHaveLength(1);
    says(`"${left[0]}"`);
  }, 60000);
});
