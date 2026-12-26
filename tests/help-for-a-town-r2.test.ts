// The help a row of the chief's list names, on the page MOVE THE ARMY (Rules/moves-help.ts), and an attack for corps that
// stand at the gate of the town they were sent to (src/campaign/goodattacks.ts). The campaign playtest of 25 December 2026,
// finds 37 and 38: "CAIRO IS THREATENED ... Nearest help: 6th Australian Division at Bahariya, in reach this month", on a
// page that began "No corps waits in the rear"; and Calcutta, besieged for seven months by a third of a division, with two
// corps that stood still beside it because it "has no room".
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { addCorps, atWar, computeSupply } from '../src/campaign/game';
import { attacksNow } from '../src/campaign/goodattacks';
import { marchOf, orderMarch } from '../src/campaign/marches';
import { garrison, siegeView } from '../src/campaign/siege';
import { loadGame, saveGame } from '../src/campaign/save';
import { helpWords } from '../src/campaign/troubleabroad';
import type { Corps, Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
interface Button { label: string; act: string; ok: boolean; tip: string }
interface Row { title: string; lines: string[]; tones?: string[]; buttons: Button[] }
interface Page { headline: string; top: Button[]; sections: { heading: string; text: string; rows: Row[] }[] }
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const read = (name: string): string => readFileSync(new URL(`../unreal/TheaterCommand/${name}`, import.meta.url), 'utf8') as string;
const game = (): Game => loadGame((TC().save() as { text: string }).text)!;
const page = (): Page => TC().page('moves') as Page;
const todo = (): { t: string; tip: string }[] => (TC().view() as { todo: { t: string; tip: string }[] }).todo;
const act = (what: string): { ok: boolean; note: string } => TC().act(what, -1) as { ok: boolean; note: string };
const SHIP: string[] = [];
for (const m of read('Source/TheaterCommand/Release2Ship.cpp').matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const doors = globalThis as { TC_BUILD_DOOR?: unknown; TC_HOME_FRONT?: unknown; TC_HOLD_ORDER?: unknown };
beforeEach(() => { doors.TC_HOME_FRONT = 1; doors.TC_BUILD_DOOR = 1; doors.TC_HOLD_ORDER = 1; });
afterEach(() => { delete doors.TC_BUILD_DOOR; delete doors.TC_HOME_FRONT; delete doors.TC_HOLD_ORDER; });

/** Britain in November 1940, as the 3D game opens it: two corps at El Alamein, two Italian ones at Mersa Matruh. */
function open(change: (g: Game) => void = () => {}): Game {
  TC().load(read('Tools/map_feel/feel3-uk-nov1940.save.json'));
  TC().r2Ship(SHIP);
  const g = game(); change(g); computeSupply(g);
  TC().load(saveGame(g)); TC().r2Ship(SHIP);
  return game();
}
const at = (g: Game, name: string) => g.regions.find((r) => r.name === name)!;
/** Takes every corps in the field at these places out of the war. */
const clear = (g: Game, ...names: string[]): void => { for (const name of names) { const r = at(g, name), gone = new Set(r.units.map((c) => c.id)); r.units = []; g.corps = g.corps.filter((c) => !gone.has(c.id)); } };
const field = (g: Game, name: string): Corps[] => at(g, name).units.filter((c) => !c.dead && c.kind !== 'fort');
const help = (p: Page) => p.sections.find((x) => x.heading === 'HELP FOR A TOWN IN DANGER');

describe('help for a town in danger', () => {
  /** Egypt as in October 1940: nobody at Cairo or before it, the Italians at El Alamein, and one division of his at the front beside them. */
  const egypt = (g: Game): void => {
    clear(g, 'Cairo', 'Alexandria', 'El Alamein', 'Palestine');
    at(g, 'El Alamein').ctrl = 'ITA';
    addCorps(g, 'ITA', 'Test host', 'inf', 3, 'El Alamein', {});
    addCorps(g, 'UK', 'Test division', 'inf', 1, 'Faiyum', {});
  };
  /** A weak Italian corps round Alexandria, nobody inside, and nobody of his nearer than Palestine. */
  const alexandria = (g: Game): void => {
    clear(g, 'Alexandria', 'Cairo', 'El Alamein', 'Mersa Matruh');
    addCorps(g, 'ITA', 'Test raiders', 'inf', 0.4, 'Alexandria', {});
  };

  // (The troops round Moscow are those that SEND n CORPS UP leaves there: "10 corps guard your capital".)
  it('says so where the help comes from the way to his capital', () => {
    TC().load(read('Tools/map_feel/feel3-sov-dec1941.save.json')); TC().r2Ship(SHIP); TC().endMonth();
    const [town] = help(page())!.rows;
    expect([town.title, town.buttons[0].label]).toEqual(['Arkhangelsk  \u00B7  threatened', 'SEND THESE 5']);
    expect([town.lines.at(-1), town.tones!.at(-1)]).toEqual(['That leaves nobody at Vladimir, on the way to Moscow, your capital.', 'amber']);
  }, 120000);

  it('the page names the army the row names, and its button sends it', () => {
    const g = open(egypt), cairo = at(g, 'Cairo').id, row = todo().find((t) => t.t === '2 TOWNS OF YOURS ARE THREATENED')!, p = page(), part = help(p)!;
    // (Alexandria, a city of his overseas, is the row's second town, and has no row of its own beside it.)
    expect(row.tip).toMatch(/ The enemy threatens Alexandria too\.$/);
    expect(todo().filter((t) => /ALEXANDRIA/.test(t.t))).toEqual([]);
    expect(row.tip).toContain('Nearest help: Test division at Faiyum, in reach this month.');
    expect(p.headline).toMatch(/^Help can reach Cairo\./);
    expect(p.sections[0]).toBe(part);
    expect(part.rows.map((r) => r.title)).toEqual(['Cairo  \u00B7  threatened']);
    expect(row.tip.startsWith(part.rows[0].lines[0])).toBe(true); // (the list's own sentence)
    expect(part.rows[0].lines.at(-1)).toBe('That leaves nobody at Faiyum, with the enemy near it.');
    expect(part.rows[0].lines.join(' ')).not.toContain('next move'); // (it is there this month)
    expect(part.rows[0].tones!.length).toBe(part.rows[0].lines.length);
    expect(part.rows[0].buttons[0]).toMatchObject({ label: 'SEND THIS ONE', act: `moves:help:${cairo}`, ok: true });
    const did = act(`moves:help:${cairo}`);
    expect(did).toMatchObject({ ok: true, note: 'Test division at Faiyum is at Cairo.' });
    expect(field(game(), 'Cairo').map((c) => c.name)).toEqual(['Test division']);
    // There is no other army that can come, and the page says no more of it.
    expect(help(page())).toBeUndefined();
    expect(act(`moves:help:${cairo}`)).toMatchObject({ ok: false, note: 'No army can come there now.' });
  });

  // ("Nearest help for Calcutta: 1 month by road", April 1942: the regiment next door had shut the town in before it was there, four dice of four.)
  it('says so where the help gets there only after the enemy has moved', () => {
    open((s) => { egypt(s); for (const c of field(s, 'Faiyum')) c.ap = 0; });
    const row = help(page())!.rows[0], i = row.lines.indexOf("It gets there only after the enemy's next move.");
    expect([row.title, i]).toEqual(['Alexandria  \u00B7  threatened', 1]);
    expect(row.tones!.length).toBe(row.lines.length);
    expect(act(row.buttons[0].act).note).toBe('Test division at Faiyum is on the road to Alexandria, there in about a month.');
  });

  // (Find 41: the corps of Alexandria saved Cairo in four games of four, and Alexandria behind it was besieged in four and lost in two.)
  it('of two armies that can come as soon, the one that lays no place of its own open; and where two would go, one stays', () => {
    const g = open((s) => { egypt(s); addCorps(s, 'UK', 'Test reserve', 'inf', 1, 'Suez', {}); addCorps(s, 'UK', 'Test watch', 'inf', 1, 'Alexandria', {}); }), cairo = at(g, 'Cairo').id;
    expect(todo().find((t) => t.t === 'CAIRO IS THREATENED')!.tip).toContain('Nearest help: Test reserve at Suez, in reach this month.');
    // (It guards nothing where it stands, so it is among those the staff sends up; and it goes to Cairo.)
    expect(help(page())).toBeUndefined();
    expect(page().sections.find((x) => x.heading === 'BRING THE RESERVES UP')!.rows[0].lines[0]).toBe('1 corps from Suez: there this month.');
    act('moves:send');
    expect(field(game(), 'Cairo').map((c) => c.name)).toEqual(['Test reserve']);
    expect(field(game(), 'Faiyum').map((c) => c.name)).toEqual(['Test division']);
    // (Where a nearer army was passed over for it, the row does not call it the nearest.)
    expect(helpWords({ region: 0, months: 0, rail: false, corps: [1], name: 'X Corps at Suez', to: 1, past: true }, false)).toBe('Best help: X Corps at Suez, in reach this month.');

    open((s) => { egypt(s); addCorps(s, 'UK', 'Test regiment', 'inf', 0.5, 'Faiyum', {}); });
    const two = help(page())!.rows[0];
    expect(two.lines.at(-1)).toBe('Test regiment stays at Faiyum, with the enemy near it.');
    expect(two.buttons[0].label).toBe('SEND THIS ONE');
    expect(act(`moves:help:${cairo}`)).toMatchObject({ ok: true, note: 'Test division at Faiyum is at Cairo.' });
    expect(field(game(), 'Faiyum').map((c) => c.name)).toEqual(['Test regiment']);
  });

  it('a besieged town: the row names who can come, and the army marches to the province beside it', () => {
    const g = open((s) => { clear(s, 'Palestine', 'Alexandria', 'Mersa Matruh'); addCorps(s, 'ITA', 'Test raiders', 'inf', 0.4, 'Palestine', {}); });
    const town = at(g, 'Palestine').id, row = todo().find((t) => t.t.endsWith(' IS BESIEGED'))!, x = help(page())!.rows.find((r) => r.title.endsWith('besieged'))!;
    expect(row.tip).toContain('Best help: the army at El Alamein, 1 month by road.');
    // (In the words of the side that holds it.)
    expect(row.tip).toContain('Its stores are not running down. Attack the army round it');
    expect(siegeView(g, town)!.lines.join(' ')).not.toMatch(/A fleet at sea there|Take the ground next door/);
    expect(x.lines[0]).toBe('An Italian corps is round Jerusalem. Best help: the army at El Alamein, 1 month by road.');
    // (Find 45 of the same day: with the chance of its attack, in both places.)
    expect(row.tip).toMatch(/Its attack on the ring would have a chance of \d\d to \d\d%\./);
    expect(x.lines[1]).toMatch(/^They would march to Sinai, beside the town, and attack from there, with a chance of \d\d to \d\d% as things stand\.$/);
    const went = field(g, 'El Alamein').map((c) => c.id);
    expect(went).toHaveLength(2);
    expect(act(x.buttons[0].act).ok).toBe(true);
    const now = game();
    for (const c of now.corps.filter((y) => went.includes(y.id))) expect([marchOf(now, c), c.reg]).toContain(at(now, 'Sinai').id);
  });

  // (Find 45: Calcutta, April 1942. Its garrison had 84 to 90 chances in a hundred and freed the town in four games of four; the
  // page named an army far off instead, and with that the town stayed besieged in four of four.)
  it('a besieged town whose garrison can break the ring: that comes first, with its chance, and no other help is called for', () => {
    const inside = (s: Game, divs: number): void => { expect(garrison(s, addCorps(s, 'UK', 'Test garrison', 'inf', divs, 'Palestine', {}))).toBe(true); };
    const shut = (divs: number, ring: number): Game => open((s) => { clear(s, 'Palestine', 'Mersa Matruh'); inside(s, divs); addCorps(s, 'ITA', 'Test raiders', 'inf', ring, 'Palestine', {}); });
    const listed = (): string => todo().find((t) => t.t === 'JERUSALEM IS BESIEGED')!.tip;
    const g = shut(2, 0.4), town = at(g, 'Palestine').id, x = help(page())!, before = saveGame(game());
    expect(x.rows.map((r) => r.title)).toEqual(['Jerusalem  \u00B7  besieged  \u00B7  its garrison can break out']);
    expect(x.text).toBe('One garrison has a fair chance or better to break the ring by itself.');
    expect(page().headline).toMatch(/^Jerusalem can break the siege alone\. /);
    const chance = /^A sortie has a chance of (\d\d to \d\d%) to drive off the army round the town and end the siege\. /.exec(x.rows[0].lines[0])![1];
    expect(listed()).toContain(`Its garrison can break out by itself, with a chance of ${chance}: SALLY OUT stands on MOVE THE ARMY and on the town's own card.`);
    expect(listed()).not.toContain('help:');
    expect(x.rows[0].buttons.map((b) => [b.label, b.act, b.ok])).toEqual([['SALLY OUT', `moves:sally:${town}`, true], ['GO THERE', `goto:region:${town}`, true]]);
    expect(saveGame(game())).toBe(before); // (looking writes nothing)
    const did = act(`moves:sally:${town}`);
    expect(did.ok).toBe(true);
    expect(did.note).toMatch(/Jerusalem/);
    // It has made its sortie: no second one is offered this month, whatever came of the first.
    expect(help(page())?.rows.some((r) => /break out/.test(r.title)) ?? false).toBe(false);
    expect(act(`moves:sally:${town}`).ok).toBe(false);

    // A chance that is only fair is said as one, and the help that can come is named beside it, with its own.
    shut(1, 0.9);
    expect(help(page())!.rows[0].title).toBe('Jerusalem  \u00B7  besieged  \u00B7  its garrison may break out');
    expect(listed()).toMatch(/Its garrison may break out by itself, with a chance of \d\d to \d\d%: .+ Nearest other help: the army at Alexandria, 1 month by road\. Its attack on the ring would have a chance of \d\d to \d\d%\.$/);
    // A poor one is not offered, and the list does not send him to it.
    const weak = shut(0.3, 1);
    expect((help(page())?.rows ?? []).filter((r) => /break out/.test(r.title))).toEqual([]);
    expect(listed()).not.toMatch(/break out|sally/i);
    expect(act(`moves:sally:${at(weak, 'Palestine').id}`)).toMatchObject({ ok: false, note: 'The chances of a sortie are poor now. Its own card shows them.' });
  });

  it('no army is called to a besieged town whose ring it could not break', () => {
    const g = open((s) => { clear(s, 'Palestine', 'Mersa Matruh'); addCorps(s, 'ITA', 'Test host', 'inf', 6, 'Palestine', {}); });
    expect(todo().find((t) => t.t === 'JERUSALEM CAN BE STORMED')!.tip).toMatch(/Its attack on the ring would have a chance of (about \d|\d to \d)%\./);
    expect((help(page())?.rows ?? []).filter((r) => r.title.startsWith('Jerusalem'))).toEqual([]);
    expect(act(`moves:help:${at(g, 'Palestine').id}`).ok).toBe(false);
  });

  // (Find 44: Cairo in November 1940 got the division of Bahariya, two marches from the Italians, and Port Said fell in four
  // games of four. Every place there lay open; the garrison of Palestine had the enemy farthest from it.)
  it('where every army that can come leaves its place open, the one whose place the enemy reaches last', () => {
    open((s) => {
      egypt(s); clear(s, 'Faiyum');
      addCorps(s, 'UK', 'Test division', 'inf', 1, 'Faiyum', {}); addCorps(s, 'UK', 'Test garrison', 'inf', 1, 'Palestine', {});
      addCorps(s, 'ITA', 'Test column', 'inf', 1, 'Alexandria', {});
    });
    expect(todo().find((t) => t.t === 'CAIRO IS THREATENED')!.tip).toContain('Best help: Test garrison in Palestine, in reach this month.');
  });

  it('a corps he sent to a besieged town stands at its gate: the attack is on the list, and its march says why it stands', () => {
    const relief = (march: boolean): Game => open((s) => {
      alexandria(s);
      const c = addCorps(s, 'UK', 'Test relief', 'inf', 2, 'Port Said', {});
      if (march) expect(orderMarch(s, c, at(s, 'Alexandria').id)).toMatchObject({ kept: true, why: '' });
    });
    const free = relief(false), row = (g: Game) => attacksNow(g).find((x) => x.at === at(g, 'Alexandria').id)!, want = row(free);
    const g = relief(true), c = g.corps.find((x) => x.name === 'Test relief')!;
    expect(marchOf(g, c)).toBe(at(g, 'Alexandria').id);
    expect(row(g)).toMatchObject({ corps: want.corps, chance: want.chance, sure: want.sure });
    expect(row(g).corps).toContain(c.id);
    // (Ships still feed it: the town's own card says so as the side that holds it reads it.)
    expect(siegeView(g, at(g, 'Alexandria').id)!.lines.at(-1)).toMatch(/Keep that water open: once an enemy fleet can close it, its stores start running down\.$/);
    // A corps he sent anywhere else stays out of it.
    const away = open((s) => { alexandria(s); orderMarch(s, addCorps(s, 'UK', 'Test relief', 'inf', 2, 'Port Said', {}), at(s, 'Palestine').id); });
    expect(attacksNow(away).flatMap((x) => x.corps)).not.toContain(away.corps.find((x) => x.name === 'Test relief')!.id);
    relief(true);
    const road = page().sections.find((x) => x.heading.startsWith('ON THEIR WAY'))!;
    expect(road.rows[0].lines).toEqual(['It stands still at Port Said: the enemy stands at Alexandria, next on the road, and an attack must open the way.']);
    act(`strike:a${at(g, 'Alexandria').id}`);
    const won = game();
    expect(field(won, 'Alexandria').filter((u) => atWar(won, u.nat, 'UK'))).toEqual([]);
    expect(marchOf(won, won.corps.find((x) => x.name === 'Test relief')!)).toBe(-1);
  });
});
