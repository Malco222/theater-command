// The way to an enemy overseas passes over a shore his army next door can take by land (src/campaign/wayover.ts, row
// wayover). Found by the newcomer's playtest of 26 December 2026, on its saved game of America in February 1946: nine
// corps ashore in Japan, four of them at Akita beside Sendai. ATTACKS WORTH MAKING had "Sendai, about 99%, 4 corps from
// Akita against 4 there", and two sections on THE WAY TO JAPAN offered the landing "Aomori to Sendai" with five corps
// that were not at Aomori yet. The player waited for ships he did not need.
import { vi } from 'vitest';
// (the save is of the whole world: the map is chosen as the rules load)
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { attacksNow } from '../src/campaign/goodattacks';
import { loadGame } from '../src/campaign/save';
import { waysOver } from '../src/campaign/wayover';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Any = Record<string, (...a: unknown[]) => any>;
// (the 3D game sets these three before it loads the rules, CampaignSession.cpp)
const flags = globalThis as { TC_HOME_FRONT?: unknown; TC_BUILD_DOOR?: unknown; TC_HOLD_ORDER?: unknown };
beforeEach(() => { flags.TC_HOME_FRONT = 1; flags.TC_BUILD_DOOR = 1; flags.TC_HOLD_ORDER = 1; });
afterEach(() => { delete flags.TC_HOME_FRONT; delete flags.TC_BUILD_DOOR; delete flags.TC_HOLD_ORDER; });
const TC = (): Any => (globalThis as unknown as { TC: Any }).TC;
const read = (path: string): string => readFileSync(new URL(path, import.meta.url), 'utf8') as string;
const SHIP: string[] = [];
for (const m of read('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp').matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
/** The saved game as the 3D game loads it, with the ship list's ON rows (the way over is one of them). */
function load(): void {
  TC().load(gunzipSync(readFileSync(new URL('./way-over/usa-1946-02-sendai-by-land.save.gz', import.meta.url))).toString());
  TC().r2Ship(SHIP);
}
const game = () => loadGame(TC().save().text)!;
interface Row { title: string; lines: string[]; buttons: { label: string }[] }
interface Section { heading: string; text: string; rows: Row[] }
const page = (): { sections: Section[] } => TC().page('moves');

describe("the way over passes a shore his army can take by land", () => {
  it('America of February 1946: Sendai is an attack from Akita, and the way to Japan names another beach', () => {
    load();
    const g = game(), id = (name: string): number => g.byName[name].id;
    expect(g.human).toBe('USA');
    expect(g.flags.wayover).toBe(1);
    // The attack his staff calls sure: Sendai, by the corps that stand at Akita next door.
    const sendai = attacksNow(g).find((x) => x.at === id('Sendai'))!;
    expect(sendai.what).toBe('attack');
    expect(sendai.sure).toBe(true);
    expect(sendai.from).toEqual([id('Akita')]);
    expect(g.byName.Sendai.nb).toContain(id('Akita'));
    // The way to Japan: from Aomori still, to a shore no sure attack of his by land has.
    const ways = waysOver(g).filter((w) => w.foe === 'JAP');
    expect(ways).toHaveLength(1);
    expect(ways[0].quay).toBe(id('Aomori'));
    expect(ways[0].beach).not.toBe(id('Sendai'));
    const sure = new Set(attacksNow(g).filter((x) => x.what === 'attack' && x.sure).map((x) => x.at));
    expect(sure.has(ways[0].beach)).toBe(false);
    // On the page: the attack stands under ATTACKS WORTH MAKING, and the way's row no longer sails to it.
    const p = page();
    const attacks = p.sections.find((s) => s.heading.startsWith('ATTACKS WORTH MAKING'))!;
    expect(attacks.rows.some((r) => r.title.startsWith('Sendai') && r.lines.some((l) => l.includes('4 corps from Akita against 4 there')))).toBe(true);
    const way = p.sections.find((s) => s.heading === 'THE WAY TO JAPAN')!;
    expect(way.rows[0].title.startsWith(`Aomori to ${g.regions[ways[0].beach].name}`)).toBe(true);
    expect(way.rows.some((r) => r.title.includes('to Sendai'))).toBe(false);
    expect(way.rows[0].buttons.map((b) => b.label)).toContain('MAKE THIS THE PLAN');
  });

  it('with no attack by land to be had there (the corps at Akita have no moves left) the way names Sendai as before', () => {
    load();
    const g = game(), id = (name: string): number => g.byName[name].id;
    for (const c of g.corps) if (!c.dead && c.nat === 'USA' && c.reg === id('Akita')) c.ap = 0;
    expect(attacksNow(g).some((x) => x.at === id('Sendai'))).toBe(false);
    const ways = waysOver(g).filter((w) => w.foe === 'JAP');
    expect(ways).toHaveLength(1);
    expect([ways[0].quay, ways[0].beach]).toEqual([id('Aomori'), id('Sendai')]);
  });
});
