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
import { siegeView } from '../src/campaign/siege';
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

  it('the page names the army the row names, and its button sends it', () => {
    const g = open(egypt), cairo = at(g, 'Cairo').id, row = todo().find((t) => t.t === 'CAIRO IS THREATENED')!, p = page(), part = help(p)!;
    expect(row.tip).toContain('Nearest help: Test division at Faiyum, in reach this month.');
    expect(p.headline).toMatch(/^Help can reach Cairo\./);
    expect(p.sections[0]).toBe(part);
    expect(part.rows.map((r) => r.title)).toEqual(['Cairo  \u00B7  threatened']);
    expect(row.tip.startsWith(part.rows[0].lines[0])).toBe(true); // (the list's own sentence)
    expect(part.rows[0].lines.at(-1)).toBe('That leaves nobody at Faiyum, with the enemy near it.');
    expect(part.rows[0].tones!.length).toBe(part.rows[0].lines.length);
    expect(part.rows[0].buttons[0]).toMatchObject({ label: 'SEND THIS ONE', act: `moves:help:${cairo}`, ok: true });
    const did = act(`moves:help:${cairo}`);
    expect(did).toMatchObject({ ok: true, note: 'Test division at Faiyum is at Cairo.' });
    expect(field(game(), 'Cairo').map((c) => c.name)).toEqual(['Test division']);
    // There is no other army that can come, and the page says no more of it.
    expect(help(page())).toBeUndefined();
    expect(act(`moves:help:${cairo}`)).toMatchObject({ ok: false, note: 'No army can come there now.' });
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
    const g = open((s) => { clear(s, 'Palestine', 'Alexandria'); addCorps(s, 'ITA', 'Test raiders', 'inf', 0.4, 'Palestine', {}); });
    const town = at(g, 'Palestine').id, row = todo().find((t) => t.t.endsWith(' IS BESIEGED'))!, x = help(page())!.rows.find((r) => r.title.endsWith('besieged'))!;
    expect(row.tip).toContain('Nearest help: British Troops in Egypt at Cairo, ');
    // (In the words of the side that holds it.)
    expect(row.tip).toContain('Its stores are not running down. Attack the army round it');
    expect(siegeView(g, town)!.lines.join(' ')).not.toMatch(/A fleet at sea there|Take the ground next door/);
    expect(x.lines[0]).toMatch(/^An Italian corps is round .*\. Nearest help: British Troops in Egypt at Cairo, /);
    expect(x.lines[1]).toBe('It would march to Sinai, beside the town, and attack from there.');
    expect(act(x.buttons[0].act).ok).toBe(true);
    const now = game(), c = now.corps.find((y) => y.name === 'British Troops in Egypt')!;
    expect([marchOf(now, c), c.reg]).toContain(at(now, 'Sinai').id);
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
