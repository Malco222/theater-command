// BRING THE RESERVES UP, by ship where the road is long (release 2; the newcomer's second night, 26 December 2026). The staff's
// plan by road never asked the ships: two American corps went from Palestine to Lashio, "there in about 5 months", where a
// click on the map ships them there in one. And CLOSE UP BEHIND THE FRONT sent five corps from Benghazi on a road of six
// months, to wait behind Soviet armies on a front that was full, with Italy across the water. What is asked:
//
// 1. A corps whose ship is there two months or more before its road goes by ship, and the row and the note say so.
// 2. No more of them than his ships can carry; the others march.
// 3. A short road stays a road, and the staff's own order for every month goes by road and never by ship.
// 4. Nobody marches more than three months only to wait behind an ally's troops; the page says why he stays.
import { describe, expect, it, vi } from 'vitest';
vi.hoisted(() => { (globalThis as { TC_FAR?: number }).TC_FAR = 1; });
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { gunzipSync } from 'node:zlib';
import { addCorps, computeSupply } from '../src/campaign/game';
import { SEA_SPARES, marchOf, waitsForShips } from '../src/campaign/marches';
import { liftLeft } from '../src/campaign/navy';
import { LONE_FAR, monthsAway, planReserves, sendReserves, type ReservePlan, type ReserveWay } from '../src/campaign/reserves';
import { loadGame } from '../src/campaign/save';
import { SEA_DANGER } from '../src/campaign/seamarch';
import type { Corps, Game } from '../src/campaign/types';
import { movesAct, reserveSections } from '../unreal/TheaterCommand/Rules/moves-page';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

const file = (name: string) => readFileSync(new URL(`../unreal/TheaterCommand/Tools/map_feel/${name}`, import.meta.url));
const BRITAIN = file('feel7-far-uk-apr1942.save.json').toString('utf8') as string;
const AMERICA = gunzipSync(file('whole-far-usa-aug1943.save.json.gz')).toString('utf8') as string;
/** Britain, April 1942, with so many more corps at one place, each with its month before it. */
function britain(where: string, n = 1): { g: Game; more: Corps[] } {
  const g = loadGame(BRITAIN)!, more: Corps[] = [];
  for (let k = 0; k < n; k++) { const c = addCorps(g, 'UK', `Test Corps ${k + 1}`, 'inf', 2, g.byName[where].id, {}); c.ap = c.apMax; more.push(c); }
  computeSupply(g);
  return { g, more };
}
const ways = (p: ReservePlan): { to: number; w: ReserveWay }[] => [...p.goals, ...p.close].flatMap((x) => x.send.map((w) => ({ to: x.front.region, w })));
const lines = (g: Game): string => reserveSections(g, true).flatMap((x) => x.rows.flatMap((r) => [r.title, ...r.lines])).join('\n');

describe('reserves far from the front', () => {
  it('go by ship where that is months sooner, and the page says so', () => {
    const { g, more: [c] } = britain('Cape Town'), at = ways(planReserves(g)!).find((x) => x.w.c === c)!;
    expect(at.w.sea).toBeTruthy();
    expect(at.w.sea!.risk).toBeLessThan(SEA_DANGER);
    expect(monthsAway(at.w)).toBeLessThanOrEqual(at.w.months - 1 - SEA_SPARES);
    expect(lines(g)).toContain('from Cape Town by ship: there in about');
    const did = movesAct(g, ['moves', 'send', String(at.to)]);
    expect(did.ok).toBe(true);
    expect(did.note).toMatch(/ by ship: .* ends the voyage\./);
    // (Over the water this month, or on the way to its ship under an order that goes over the sea.)
    expect(c.reg === at.w.sea!.via || waitsForShips(g, c)).toBe(true);
  });

  it('no more of them than his ships can carry', () => {
    const { g, more } = britain('Cape Town', 3);
    g.nations.UK.sealift -= liftLeft(g, 'UK') - 1;
    const left = liftLeft(g, 'UK'), sail = ways(planReserves(g)!).filter((x) => x.w.sea);
    expect(left).toBe(1);
    expect(sail).toHaveLength(1);
    expect(more).toContain(sail[0].w.c);
  });

  it('march where the road is short, and always by the order for every month', () => {
    const near = britain('Mombasa'), way = ways(planReserves(near.g)!).find((x) => x.w.c === near.more[0])!;
    expect(way.w.sea).toBeUndefined();
    const { g, more: [c] } = britain('Cape Town');
    const did = sendReserves(g, planReserves(g)!, -1, false);
    expect(did.went.some((w) => w.c === c)).toBe(true);
    expect(did.went.every((w) => !w.sea)).toBe(true);
    expect(waitsForShips(g, c)).toBe(false);
    expect(marchOf(g, c)).toBeGreaterThanOrEqual(0);
  });

  it('stay where they are when only an ally\'s full front lies at the end of a long road', () => {
    const g = loadGame(AMERICA)!, plan = planReserves(g)!, held = g.byName.Benghazi.units.filter((c) => c.nat === 'USA' && c.kind !== 'fort');
    expect(held.length).toBeGreaterThan(0);
    for (const x of plan.close) {
      const his = g.regions[x.front.region].ctrl === 'USA' || [...x.front.held, ...x.front.coming].some((c) => c.nat === 'USA' && c.kind !== 'fort') || x.front.behind!.some((id) => { const f = plan.now.fronts.find((y) => y.region === id); return !!f && (g.regions[id].ctrl === 'USA' || [...f.held, ...f.coming].some((c) => c.nat === 'USA' && c.kind !== 'fort')); });
      if (!his) for (const w of x.send) expect([x.front.region, w.months <= LONE_FAR]).toEqual([x.front.region, true]);
    }
    const gone = new Set(ways(plan).map((x) => x.w.c));
    expect(held.filter((c) => gone.has(c))).toEqual([]);
    expect(lines(g)).not.toMatch(/from Benghazi: there in about/);
  });
});
