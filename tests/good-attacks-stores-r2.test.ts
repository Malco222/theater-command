// ATTACKS WORTH MAKING on ground his supplies would not reach (src/campaign/goodattacks.ts, hungryAt; the second night of whole
// campaigns, 26 December 2026): Italy's armies took Khartoum, Kosti and El Obeid at one press each, past the last road their
// stores go by, and laid down their arms there three months later. The list now says so, and the press for all leaves it to him.
import { afterEach, beforeAll, beforeEach, describe, expect, it, vi } from 'vitest';
vi.hoisted(() => { (globalThis as unknown as { TC_FAR: number }).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { addCorps, atWar, computeSupply, hostileUnits, removeCorps, setWar, storesEnd } from '../src/campaign/game';
import { attacksNow, readAgain } from '../src/campaign/goodattacks';
import { loadGame, saveGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { boldest } from '../unreal/TheaterCommand/Rules/moves-around';

type Call = (...a: unknown[]) => unknown;
interface Row { title: string; lines: string[] }
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const game = (): Game => loadGame((TC().save() as { text: string }).text)!;
const SHIP: string[] = [];
for (const m of (readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', import.meta.url), 'utf8') as string).matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const doors = globalThis as { TC_HOLD_ORDER?: unknown };
beforeEach(() => { doors.TC_HOLD_ORDER = 1; });
afterEach(() => { delete doors.TC_HOLD_ORDER; });
let start = '';
beforeAll(() => { TC().start({ human: 'ITA', view: 'grand', seed: 7, world: true, ship: SHIP }); start = (TC().save() as { text: string }).text; }, 180000);

/** Italy at war with Britain, three good corps of its own at `from`, and one weak British corps alone at `at`. */
function set(from: string, at: string): Game {
  const g = loadGame(start)!;
  if (!atWar(g, 'ITA', 'UK')) setWar(g, 'ITA', 'UK');
  const a = g.byName[from], b = g.byName[at];
  for (const r of [a, b]) for (const c of [...r.units, ...(r.garr ?? [])]) removeCorps(g, c);
  a.ctrl = 'ITA'; b.ctrl = 'UK';
  for (let i = 0; i < 3; i++) addCorps(g, 'ITA', `Test Corps ${i + 1}`, 'mot', 3, from, {});
  Object.assign(addCorps(g, 'UK', 'Outpost', 'inf', 1, at, {}), { str: 0.5 });
  computeSupply(g);
  TC().load(saveGame(g)); TC().r2Ship(SHIP);
  return game();
}

const rowOf = (name: string): Row | undefined => (TC().page('moves') as { sections: { heading: string; rows: Row[] }[] }).sections.find((x) => x.heading.startsWith('ATTACKS WORTH MAKING'))?.rows.find((r) => r.title.startsWith(name));

describe('an attack past the end of his stores', () => {
  it('Khartoum from Kassala: said on the row, and left to him by the press for all', () => {
    const g = set('Kassala', 'Khartoum'), at = g.byName.Khartoum;
    expect(storesEnd(g, 'ITA', at)).toBe(true);
    const x = attacksNow(g).find((y) => y.at === at.id)!;
    expect([x.hungry, x.sure, x.chance >= 0.7]).toEqual([true, false, true]);
    expect(rowOf('Khartoum')!.lines).toContain('No supplies would reach your army at Khartoum, so it is yours to call.');
    // (Read again as the press reads it, and never the one attack a front that stands still is told of.)
    expect(readAgain(g, x)).toMatchObject({ hungry: true, sure: false });
    expect(boldest(g)?.at).not.toBe(at.id);
    TC().act('strike:all', -1);
    expect(game().byName.Khartoum.ctrl).toBe('UK');
    // His own press on the row still takes it.
    TC().act(`strike:a${at.id}`, -1);
    expect(game().corps.filter((c) => c.nat === 'ITA' && c.reg === at.id).length).toBeGreaterThan(0);
  });
  it('Kassala from Keren, where his lorries still come: no word of it, and a sure attack', () => {
    const g = set('Keren', 'Kassala'), at = g.byName.Kassala;
    expect(storesEnd(g, 'ITA', at)).toBe(false);
    const x = attacksNow(g).find((y) => y.at === at.id)!;
    expect([x.hungry, x.sure]).toEqual([undefined, true]);
    expect(rowOf('Kassala')!.lines.join(' ')).not.toMatch(/supplies/);
  });
  it('an enemy capital is worth the hunger: a sure attack, with the warning on its row', () => {
    const g = set('Kassala', 'Khartoum'), at = g.byName.Khartoum;
    g.nations.UK.capital = at.id;
    const x = attacksNow(g).find((y) => y.at === at.id)!;
    expect([x.hungry, x.sure]).toEqual([true, true]);
  });
});
