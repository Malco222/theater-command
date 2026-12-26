// SHORES YOU COULD LAND ON, for an army that has the enemy's shore across the water (release 2; the newcomer's night of
// 26 December 2026). America of April 1941 had eight corps in Cornwall and West Country, and MOVE THE ARMY had no list of
// shores for it: the only front the page knew was Japan's border at Hong Kong, at peace. The same page told those corps they
// "need ships", and a shore that was looked at and found too dangerous to reach went from the page without a word.
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { atWar, computeSupply, removeCorps } from '../src/campaign/game';
import { SHORE_RISK, shoresNow } from '../src/campaign/goodshores';
import { planReserves } from '../src/campaign/reserves';
import { loadGame, saveGame } from '../src/campaign/save';
import { planSea } from '../src/campaign/seareserves';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
interface Button { label: string; act: string; ok: boolean; tip: string }
interface Page { headline: string; top: Button[]; sections: { heading: string; text: string; rows: { title: string; lines: string[]; buttons: Button[] }[] }[] }
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const read = (name: string): string => readFileSync(new URL(`../unreal/TheaterCommand/${name}`, import.meta.url), 'utf8') as string;
const war = (): Game => loadGame((TC().save() as { text: string }).text)!;
const page = (): Page => TC().page('moves') as Page;
const act = (what: string): { ok: boolean; note: string } => { const d = TC().act(what, -1) as { ok: boolean; note: string }; return { ok: d.ok, note: d.note }; };
const SHIP: string[] = [];
for (const m of read('Source/TheaterCommand/Release2Ship.cpp').matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const doors = globalThis as { TC_BUILD_DOOR?: unknown; TC_HOME_FRONT?: unknown; TC_HOLD_ORDER?: unknown };
beforeEach(() => { doors.TC_HOME_FRONT = 1; doors.TC_BUILD_DOOR = 1; doors.TC_HOLD_ORDER = 1; });
afterEach(() => { delete doors.TC_BUILD_DOOR; delete doors.TC_HOME_FRONT; delete doors.TC_HOLD_ORDER; });

/** Britain in November 1940: a front in Egypt, an army at home, and Germany across the Channel. */
function britain(change: (g: Game) => void = () => {}): Game {
  TC().load(read('Tools/map_feel/feel3-uk-nov1940.save.json')); TC().r2Ship(SHIP);
  const g = war(); change(g); computeSupply(g);
  TC().load(saveGame(g)); TC().r2Ship(SHIP);
  return war();
}
const shores = () => page().sections.find((x) => x.heading.startsWith('SHORES YOU COULD LAND ON'));

describe('an army with the enemy\'s shore across the water', () => {
  it('is told that it waits for a landing, not that it needs ships', () => {
    const g = britain(), p = planSea(g, planReserves(g))!, poised = new Set(p.poised);
    expect(p.poised.length).toBeGreaterThan(1);
    expect(p.idle.some((c) => poised.has(c))).toBe(false);
    const stay = page().sections.find((x) => x.heading.startsWith('BRING THE RESERVES UP'))!.rows.find((x) => / stays? where /.test(x.title))!;
    expect(stay.lines.join(' ')).toMatch(new RegExp(`\\b${p.poised.length} corps have the enemy's shore across the water, and wait for a landing of yours: `));
    expect(stay.lines.join(' ')).not.toMatch(/corps needs? ships/);
  }, 60000);

  it('has the list of shores though he fights on land elsewhere, with why each is not on it', () => {
    const g = britain(), s = shoresNow(g)!, text = shores()!.text;
    // How far off it is, at the one where he comes nearest to holding on.
    const near = /than you could hold off: at (.+) about (\d+) divisions? against your (\d+)\.$/m.exec(text)!;
    expect(s.strong.map((x) => g.regions[x.to].name)).toContain(near[1]);
    expect(Number(near[2])).toBeGreaterThan(Number(near[3]));
    expect(s.shores).toEqual([]);
    expect(planReserves(g)!.now.fronts.some((f) => f.war)).toBe(true);
    expect(text).toContain('Your staff names no shore it would land on this month.');
    for (const [list, why] of [[s.strong.map((x) => x.to), 'the enemy could bring more against them'], [s.poor.map((x) => x.to), 'would most likely be thrown back or cut off'], [s.dark, 'You cannot see what stands at']] as const) {
      expect(list.length).toBeGreaterThan(0);
      expect(text.split('\n').find((x) => x.includes(why))).toContain(g.regions[list[0]].name);
    }
  }, 60000);

  it('hears it where only the crossing is in the way, and what of his own would help', () => {
    // Nobody of the enemy's army is left to throw a landing back; his ships are, four times as many of them, and three in four of Britain's lie broken.
    const g = britain((x) => {
      for (const c of [...x.corps]) if (!c.dead && atWar(x, 'UK', c.nat)) removeCorps(x, c);
      for (const f of x.fleets) for (const k of Object.keys(f.ships) as (keyof typeof f.ships)[]) f.ships[k] = Math.ceil(f.ships[k] * (f.nat === 'UK' ? 0.25 : f.nat === 'GER' ? 4 : 1));
    }), s = shoresNow(g)!;
    expect(s.wild.length).toBeGreaterThan(0);
    for (const w of s.wild) { expect(w.risk).toBeGreaterThanOrEqual(SHORE_RISK); expect(w.then).toBeLessThan(w.risk); expect(s.shores.some((x) => x.to === w.to)).toBe(false); }
    const line = shores()!.text.split('\n').find((x) => x.includes('The crossing is too dangerous today'))!, near = s.wild[0];
    expect(line).toContain(g.regions[near.to].name);
    expect(line).toContain(`about ${Math.round(near.risk * 100)}% of the men would be caught at sea`);
    expect(line).toContain(`What helps most: ${near.help[0].toLowerCase()}${near.help.slice(1)} (then about ${Math.round(near.then * 100)}%).`);
  }, 60000);
});
