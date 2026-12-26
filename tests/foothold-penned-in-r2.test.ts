// A foothold penned in (release 2, the second night of whole campaigns, 26 December 2026; navy.ts pennedIn, seareserves.ts SEA_STOOD,
// reserves.ts, Rules/moves-sea.ts). Japan in Anything goes landed at Foochow in December 1939: a town with room for five corps, and
// fifteen of China's round it. The war then stood still for two years. No page named another shore, since its army "could march there";
// the four strongest corps stood in Sapporo "for the crossing you have planned", which was the one to Foochow; no more were sent to
// Foochow, for it was sure to fall, and did not; and with 27 corps idle at home in the end the chief's list had no row for them.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore the same
import { gunzipSync } from 'node:zlib';
import { beforeEach, describe, expect, it, vi } from 'vitest';
vi.hoisted(() => { (globalThis as { TC_FAR?: number }).TC_FAR = 1; });
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { foeShores, hisReach, pennedIn, planCrossing, plannedCrossing } from '../src/campaign/navy';
import { planReserves, reservesOf } from '../src/campaign/reserves';
import { loadGame, saveGame } from '../src/campaign/save';
import { SEA_STOOD, planSea } from '../src/campaign/seareserves';
import type { Game, Region } from '../src/campaign/types';
import { WAYOVER } from '../src/campaign/wayoverrule';

const TC = (): any => (globalThis as any).TC;
// The switches the shipped game has on.
const cpp = readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', import.meta.url), 'utf8') as string;
const SHIP: string[] = [];
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);
const war = gunzipSync(readFileSync('unreal/TheaterCommand/Tools/pacific_run/saves/jap-1940-02-foothold-penned-in.json.gz')).toString();
const at = (g: Game, n: string): Region => g.regions.find((r) => r.name === n)!;
const row = (): any => TC().view().todo.find((r: any) => r.t === 'YOUR ARMY WAITS FOR A LANDING');

/** February 1940: four Japanese corps in Foochow, nothing taken since December, eighteen divisions of China's round it. */
let g: Game, foot: Region;
beforeEach(() => { g = loadGame(war)!; foot = at(g, 'Foochow'); });

describe('a foothold penned in', () => {
  it('is no front to march from: the other shores of that enemy are named again', () => {
    expect([...pennedIn(g, 'JAP')]).toEqual([foot.id]);
    const shores = foeShores(g, 'JAP').map((r) => r.name);
    expect(shores).toContain('Nanking');
    // (What stands next to it is still its own army's to take.)
    expect(shores).not.toContain('Wenchow');
    expect(hisReach(g, 'JAP')[at(g, 'Wenchow').id]).toBe(1);
  });

  it('only while nothing has been taken for months, and the enemy beside it is far the stronger', () => {
    foot.since = g.turn - WAYOVER.penned.months + 1;
    expect(pennedIn(g, 'JAP').size).toBe(0);
    expect(foeShores(g, 'JAP').map((r) => r.name)).not.toContain('Nanking');
    foot.since = g.turn - WAYOVER.penned.months;
    expect(pennedIn(g, 'JAP').size).toBe(1);
    for (const j of foot.nb) for (const u of g.regions[j].units) u.str *= 0.4;
    expect(pennedIn(g, 'JAP').size).toBe(0);
  });

  it('is sent a corps more while it has room, for it has stood; one just taken is not', () => {
    const sent = (): number => planSea(g, planReserves(g))?.goals.find((y) => y.front.region === foot.id)?.send.length ?? 0;
    expect(g.turn - foot.since).toBeGreaterThanOrEqual(SEA_STOOD);
    expect(sent()).toBe(1);
    const fresh = loadGame(war)!;
    at(fresh, 'Foochow').since = fresh.turn - SEA_STOOD + 1;
    expect(planSea(fresh, planReserves(fresh))?.goals.some((y) => y.front.region === foot.id) ?? false).toBe(false);
  });
});

describe('a landing that is done', () => {
  it('keeps nobody waiting on its quay', () => {
    const waits = (s: Game): number => reservesOf(s)!.stays.filter((x) => x.why === 'plan').flatMap((x) => x.corps).length;
    // (The plan it was still stands in the war's own notes: Sapporo to Foochow.)
    expect(g.flags['st:quay:JAP'] - 1).toBe(at(g, 'Sapporo').id);
    expect(plannedCrossing(g, 'JAP')).toBeNull();
    expect(waits(g)).toBe(0);
    expect(planCrossing(g, 'JAP', at(g, 'Sapporo'), at(g, 'Nanking'))).toBe(true);
    expect(waits(loadGame(saveGame(g))!)).toBe(4);
  });
});

describe('YOUR ARMY WAITS FOR A LANDING', () => {
  it('names the way to the enemy, and goes once a crossing is the plan', () => {
    TC().load(war);
    TC().r2Ship(SHIP);
    const r = row();
    expect(r.k).toBe('page:moves');
    expect(r.tip).toMatch(/^\d+ of your \d+ divisions stand with the sea between them and the enemy, most of them at Sapporo, .+, and no front your ships can reach has a use for them all\. Your staff sees a way to China itself: from \w+ to Nanking/);
    const plan = TC().page('moves').sections.flatMap((s: any) => s.rows).flatMap((x: any) => x.buttons).find((b: any) => /^moves:way:\d+\.\d+$/.test(b.act));
    expect(TC().act(plan.act).ok).toBe(true);
    expect(row()).toBeUndefined();
  });
});
