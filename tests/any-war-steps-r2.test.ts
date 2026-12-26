// The Mac's picture steps of Peace talks in every war (Tools/pacific_run/any-war.steps.txt): every sentence that file
// tells the Mac's reader to look for is asked of the rules here, on the two saved games that lie gzipped beside it,
// loaded as the 3D game loads them (the ship list's ON rows; the saved games carry this rule's switch themselves), so
// that a change of words, or a rules change that moves a scene, is seen here before a Mac run is read against a stale
// file.
import { vi } from 'vitest';
// (the saves are of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { anyWarSet } from '../src/campaign/parley';
import { loadGame } from '../src/campaign/save';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Any = Record<string, (...a: unknown[]) => any>;
// (the 3D game sets these three before it loads the rules, CampaignSession.cpp)
const flags = globalThis as { TC_HOME_FRONT?: unknown; TC_BUILD_DOOR?: unknown; TC_HOLD_ORDER?: unknown };
beforeEach(() => { flags.TC_HOME_FRONT = 1; flags.TC_BUILD_DOOR = 1; flags.TC_HOLD_ORDER = 1; });
afterEach(() => { delete flags.TC_HOME_FRONT; delete flags.TC_BUILD_DOOR; delete flags.TC_HOLD_ORDER; });
const TC = (): Any => (globalThis as unknown as { TC: Any }).TC;
const DIR = '../unreal/TheaterCommand/Tools/pacific_run/';
const SRC = '../unreal/TheaterCommand/Source/TheaterCommand/';
const read = (path: string): string => readFileSync(new URL(path, import.meta.url), 'utf8') as string;
const steps = read(`${DIR}any-war.steps.txt`);
const orders = steps.split('\n').filter((l) => l && !l.startsWith('#'));
const plain = (t: string): string => t.replace(/\s+/g, ' ');
const notes = plain(steps.split('\n').filter((l) => l.startsWith('#')).map((l) => l.slice(1).trim()).join(' '));
const says = (sentence: string): void => { expect(notes).toContain(plain(sentence)); };
const SHIP: string[] = [];
for (const m of read(`${SRC}Release2Ship.cpp`).matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const ITALY = 'ita-1944-07-italy-alone', SOVIET = 'sov-1944-01-war-in-the-west';
function load(name: string): void {
  expect(orders).toContain(`load\t${name}.json\tdoes`);
  TC().load(gunzipSync(readFileSync(new URL(`${DIR}saves/${name}.json.gz`, import.meta.url))).toString());
  TC().r2Ship(SHIP);
}
const game = () => loadGame(TC().save().text)!;
interface Entry { nat: string; title: string; lines: string[]; tones: string[]; buttons: { label: string; act: string; tip: string; danger?: boolean }[] }
interface Page { title: string; headline: string; sections: { heading: string; rows: Entry[] }[] }
const page = (): Page => TC().page('peace') as Page;
const block = (heading: string): Entry[] => page().sections.find((s) => s.heading === heading)?.rows ?? [];
const row = (title: string): Entry => block('AT WAR WITH YOU').find((r) => r.title === title)!;
/** An entry's lines from the price it names on: the price, who signs beside it, and what the rule Your word follows you says of his name (goodname, on in the ship list). */
const fromPrice = (e: Entry): string[] => e.lines.slice(e.lines.findIndex((l) => l.startsWith('It would sign today')));

describe('the picture steps of Peace talks in every war say what the rules give', () => {
  it('loads its two saved games as written, with the switch on in each', () => {
    expect(orders.filter((l) => /^(start|load)\t/.test(l))).toEqual([`load\t${ITALY}.json\tdoes`, `load\t${SOVIET}.json\tdoes`]);
    expect(orders).toHaveLength(20);
    says('ONE launch, 20 steps');
    load(ITALY);
    let g = game();
    expect([g.human, TC().view().date, anyWarSet(g), TC().view().anyWar, g.nations.GER.alive]).toEqual(['ITA', 'July 1944', true, true, false]);
    expect(g.nations.ITA.atWar).toEqual(['UK', 'CAN', 'SAF', 'NEP', 'AUS', 'NZL', 'USA', 'FRA', 'BEL', 'NED', 'LUX', 'SOV']);
    says('Italy, July 1944');
    says('alone against Britain, America, France and the Soviet Union');
    load(SOVIET);
    g = game();
    expect([g.human, TC().view().date, anyWarSet(g), g.nations.SOV.atWar]).toEqual(['SOV', 'January 1944', true, ['GER', 'ITA', 'SVK', 'HUN', 'ROM']]);
    says('the Soviet Union, January 1944');
    says('at war with Germany, Italy, Slovakia, Hungary and Romania');
    // (without the switch neither has the room at all)
    TC().act('anywarrule:off');
    expect(TC().page('peace')).toEqual({ ok: false });
    says('Without the switch neither has a room PEACE TALKS at all');
  });

  it('Italy alone reads four great powers, three of them with a price, and no lesser country', () => {
    load(ITALY);
    expect(page().title).toBe('PEACE TALKS');
    expect(page().headline).toBe('Nobody you are fighting signs as things stand, but 3 of them would for a price.');
    says(`headed "${page().headline}"`);
    const rows = block('AT WAR WITH YOU');
    expect(rows.map((r) => r.title)).toEqual(['The Soviet Union', 'Britain', 'America', 'France']);
    says('Four entries under AT WAR WITH YOU: The Soviet Union, Britain, America, France, and none for a lesser country');
    const sov = row('The Soviet Union'), uk = row('Britain'), usa = row('America'), fra = row('France');
    expect(sov.lines.at(-1)).toBe('It names no price yet: this war is young, and it wants to see how it goes until January 1945.');
    expect(sov.buttons.map((b) => b.label)).toEqual(['ASK FOR PEACE']);
    says(`The Soviet Union's last line reads "${sov.lines.at(-1)}" and it has one button, ASK FOR PEACE`);
    expect(fromPrice(uk)).toEqual(['It would sign today at a price: you hand back Khartoum, Asyut, Kampala and 38 more; you give up Addis Ababa, Asmara, Benghazi and 2 more; it keeps Tripoli, Bir Hakeim, Hon and 2 more, which it holds.', 'Australia, Canada, South Africa, New Zealand and Nepal sign when Britain does.', 'Your name: Japan and Thailand fight on against Britain, and will remember that you made your own peace.']);
    expect(uk.tones.slice(-3)).toEqual(['amber', 'muted', 'amber']);
    says(`Britain's last three lines read, the first in amber, "${uk.lines.at(-3)}" and "${uk.lines.at(-2)}" and, in amber again (the rule Your word follows you), "${uk.lines.at(-1)}"`);
    expect(uk.buttons.map((b) => [b.label, !!b.danger])).toEqual([['ASK FOR PEACE', false], ['PAY THE PRICE', true]]);
    says('two buttons: ASK FOR PEACE, and in red PAY THE PRICE');
    expect(fromPrice(usa)).toEqual(['It would sign today at a price: you give up Asmara, Benghazi, Mogadishu and 1 more.', 'Your name: Japan fights on against the United States, and will remember that you made your own peace.']);
    says(`America's line: "${fromPrice(usa)[0]}"`);
    expect(fromPrice(fra)).toEqual(['It would sign today at a price: you hand back Fort-Lamy, Abeche, Ati and 13 more; you give up Piedmont.', 'Belgium, Luxembourg and the Netherlands sign when France does.']);
    says(`France's last two: "${fra.lines.at(-2)}" and "${fra.lines.at(-1)}"`);
    // (the picture steps press the first button of a name: it must be Britain's)
    expect(rows.flatMap((r) => r.buttons).find((b) => b.label === 'PAY THE PRICE')!.act).toBe('parley:price:UK');
    says('the first PAY THE PRICE on the page is Britain\'s');
  });

  it('Britain\'s price is paid, the dominions and Nepal leave the war with it, and a month later the truce has run a month', () => {
    load(ITALY);
    expect(orders.filter((l) => l === 'press\tPAY THE PRICE\tdoes')).toHaveLength(2);
    const did = TC().act('parley:price:UK') as { ok: boolean; note: string };
    expect(did).toMatchObject({ ok: true, note: 'Italy buys peace from Britain: it gives up Addis Ababa, Asmara, Benghazi and 7 more and hands back Khartoum, Asyut, Kampala and 38 more. The works on order at Tobruk are taken back: 1,200 returns to the treasury.' });
    says(`The note says "${did.note}"`);
    expect(page().headline).toBe('Nobody you are fighting signs as things stand, but France would for a price.');
    says(`"${page().headline}"`);
    expect(block('AT WAR WITH YOU').map((r) => r.title)).toEqual(['The Soviet Union', 'America', 'France']);
    expect(block('TRUCES').map((r) => r.lines)).toEqual([['Truce with Britain: 24 of 24 months left. Its staff makes no war on you while it lasts. Declaring war on it ends the truce.']]);
    says(`under TRUCES: "${block('TRUCES')[0].lines[0]}"`);
    expect(row('America').lines.at(-1)).toBe('It names no price: you have too little left to give.');
    says(`America's entry now ends "${row('America').lines.at(-1)}"`);
    const g = game(), at = (name: string): number => g.regions.findIndex((r) => r.name === name);
    expect(g.nations.ITA.atWar).toEqual(['USA', 'FRA', 'BEL', 'NED', 'LUX', 'SOV']);
    expect(['Khartoum', 'Asyut', 'Addis Ababa', 'Asmara', 'Benghazi', 'Tobruk', 'Malta'].map((n) => g.regions[at(n)].ctrl === 'ITA')).toEqual([false, false, false, false, false, false, false]);
    const theirs = new Set(['UK', 'CAN', 'SAF', 'AUS', 'NZL', 'NEP']);
    expect(g.corps.filter((c) => c.nat === 'ITA' && !c.dead && theirs.has(g.regions[c.reg].ctrl)).map((c) => c.name)).toEqual([]);
    says('East Africa, Egypt and the Sudan wear Britain\'s color again, and no Italian army stands there');
    expect(TC().view().round.bright).toBe(1);
    says('one army still has moves left: the first press shows the nudge');
    expect(orders.filter((l) => l.startsWith('end-month'))).toEqual(['end-month', 'end-month\t\tdoes', 'end-month', 'end-month\t\tdoes']);
    const e = TC().endMonth() as { month?: { lead?: { headline?: string } } };
    expect([TC().view().date, e.month?.lead?.headline]).toEqual(['August 1944', 'Peace between Italy and Britain']);
    says('August 1944, and the month\'s card, which leads "Peace between Italy and Britain"');
    expect(block('TRUCES')[0].lines[0]).toContain('23 of 24 months left');
    says('the truce now has "23 of 24 months left"');
    expect(game().nations.ITA.atWar).toEqual(['USA', 'FRA', 'BEL', 'NED', 'LUX', 'SOV']);
  });

  it('the Soviet Union reads Germany and Italy, pays Germany, and Germany\'s lesser allies sign with it', () => {
    load(SOVIET);
    expect(page().headline).toBe('Nobody you are fighting signs as things stand, but 2 of them would for a price.');
    says(`headed "${page().headline}"`);
    expect(block('AT WAR WITH YOU').map((r) => r.title)).toEqual(['Germany', 'Italy']);
    says('Two entries: Germany and Italy, none for Slovakia, Hungary or Romania');
    const ger = row('Germany'), ita = row('Italy');
    expect(fromPrice(ger)).toEqual(['It would sign today at a price: you hand back Bessarabia and Dobruja; it keeps Vinnitsa, which it holds.', 'Romania, Hungary and Slovakia sign when Germany does.', 'Your name: Britain, the United States, Australia and 19 more fight on against Germany, and will remember that you made your own peace.']);
    says(`Germany's last three lines read "${ger.lines.at(-3)}" and "${ger.lines.at(-2)}" and, in amber, "${ger.lines.at(-1)}"`);
    expect(fromPrice(ita)[0]).toBe('It would sign today for no ground: each side gives back what it has taken.');
    expect(ita.buttons.map((b) => b.label)).toEqual(['ASK FOR PEACE', 'MAKE PEACE']);
    says(`Italy's reads "${fromPrice(ita)[0]}", and its second button is MAKE PEACE`);
    expect(block('AT WAR WITH YOU').flatMap((r) => r.buttons).find((b) => b.label === 'PAY THE PRICE')!.act).toBe('parley:price:GER');
    const did = TC().act('parley:price:GER') as { ok: boolean; note: string };
    expect(did).toMatchObject({ ok: true, note: 'The Soviet Union buys peace from Germany: it gives up Vinnitsa and hands back Bessarabia and Dobruja.' });
    says(`The note says "${did.note}"`);
    expect(block('AT WAR WITH YOU').map((r) => r.title)).toEqual(['Italy']);
    expect(block('TRUCES').map((r) => r.lines)).toEqual([['Truce with Germany: 24 of 24 months left. Its staff makes no war on you while it lasts. Declaring war on it ends the truce.']]);
    says(`only Italy is left under AT WAR WITH YOU, and under TRUCES stands "${block('TRUCES')[0].lines[0]}"`);
    const g = game();
    expect(g.nations.SOV.atWar).toEqual(['ITA']);
    expect(g.regions.find((r) => r.name === 'Bessarabia')!.ctrl).toBe('ROM');
    says('Bessarabia wears Romania\'s color again');
    const e = TC().endMonth() as { month?: { lead?: { headline?: string } } };
    expect([TC().view().date, e.month?.lead?.headline]).toEqual(['February 1944', 'Peace between the Soviet Union and Germany']);
    says('February 1944, and the month\'s card leads "Peace between the Soviet Union and Germany"');
    expect(game().nations.SOV.atWar).toEqual(['ITA']);
  });

  it('ends on the Options shelf THIS WAR, where the switch is', () => {
    expect(orders.slice(-4)).toEqual(['press\tMENU', 'press\tOPTIONS', 'press\tTHIS WAR', 'press\tBACK TO THE WAR']);
    expect(read(`${SRC}Campaign/CampaignOptionShelves.h`)).toContain('{ TEXT("anywarrule"), TEXT("war") }');
    expect(read(`${SRC}Campaign/CampaignPlayerController.cpp`)).toContain('Add(TEXT("anywarrule"), TEXT("Peace talks in every war"),');
    says('OPTIONS, THIS WAR: the switch "Peace talks in every war" reads ON');
  });
});
