// Fresh corps for tired ones (release 2; the late wars' third round, 26 December 2026). The Soviet Union by hand stood
// still for three years: a front six provinces wide, full of corps at a quarter to a half of their strength, and 27 corps
// at full strength in the towns behind it that the page had no place for.
//
// 1. A corps under half its strength at a full front changes places with a fresh one that waits within a month's march:
//    the page says who before anything is ordered, and never more than half of the corps at one place change in a month.
// 2. One press does all of it, one on a row that place alone. The tired one stands behind the front, the fresh one at it.
// 3. A corps told to hold its line, one with a road of its own and one that came this month where he sent it stay.
// 4. With SEND THEM UP EVERY MONTH it happens as his month opens; without it, the chief's list has a row for it.
// 5. Fresh corps that wait far behind set off when too few stand near. Asking changes nothing, and a war nobody plays has none.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import { beforeAll, describe, expect, it } from 'vitest';

(globalThis as unknown as { TC_FAR?: number }).TC_FAR = 1;
type Mods = typeof import('../src/campaign/relief') & typeof import('../src/campaign/reserves') & typeof import('../src/campaign/save') & typeof import('../src/campaign/round') & typeof import('../src/campaign/marches') & typeof import('../unreal/TheaterCommand/Rules/moves-relief') & typeof import('../unreal/TheaterCommand/Rules/moves-page') & typeof import('../src/campaign/game');
type Game = import('../src/campaign/types').Game;
type Corps = import('../src/campaign/types').Corps;
let m: Mods;
const TEXT = gunzipSync(readFileSync(new URL('./far-quay/soviet-union-january-1944.save.gz', import.meta.url))).toString();

beforeAll(async () => {
  await import('../unreal/TheaterCommand/Rules/campaign-bridge');
  m = Object.assign({}, await import('../src/campaign/relief'), await import('../src/campaign/reserves'), await import('../src/campaign/save'), await import('../src/campaign/round'), await import('../src/campaign/marches'), await import('../unreal/TheaterCommand/Rules/moves-relief'), await import('../unreal/TheaterCommand/Rules/moves-page'), await import('../src/campaign/game')) as Mods;
}, 300_000);

/** The Soviet Union of January 1944 in his hands, its reserves sent up as the page's press does, then `worn` corps at each full place of the front at 0.3 and the rest of the army whole. */
function war(worn = 2): { g: Game; at: number[] } {
  const g = m.loadGame(TEXT)!;
  g.human = 'SOV';
  g.phase = g.order.indexOf('SOV');
  for (const c of g.corps) if (c.nat === 'SOV') { c.str = 1; c.ap = Math.max(c.ap, 4); }
  for (let k = 0; k < 6; k++) { const p = m.planReserves(g); if (!p || !p.goals.length) break; m.sendReserves(g, p); for (const c of g.corps) if (c.nat === 'SOV') c.ap = Math.max(c.ap, 4); }
  const at: number[] = [];
  for (const f of m.planReserves(g)!.now.fronts.filter((x) => x.war && x.weight > 0 && x.held.length >= 3)) {
    const there = f.held.filter((c) => c.nat === 'SOV' && m.freeToGo(g, c)).slice(0, worn);
    for (const c of there) c.str = 0.3;
    if (there.length) at.push(f.region);
  }
  return { g, at };
}
const plan = (g: Game): ReturnType<Mods['planRelief']> => m.planRelief(g, m.planReserves(g));

describe('fresh corps for tired ones', () => {
  it('names who changes with whom, never more than half of a place, and changes nothing by asking', () => {
    const { g } = war(5), before = JSON.stringify(g), p = plan(g);
    expect(p.swaps.length).toBeGreaterThan(1);
    expect(JSON.stringify(g)).toBe(before);
    for (const x of p.swaps) {
      expect(x.tired.str).toBeLessThan(m.RESERVE_WORN);
      expect(x.fresh.str).toBeGreaterThanOrEqual(m.RELIEF_FRESH);
      expect(x.fresh.divs * x.fresh.str).toBeGreaterThanOrEqual(m.RELIEF_GAIN * x.tired.divs * x.tired.str);
      expect(x.back).not.toBe(x.front);
    }
    const by = new Map<number, number>();
    for (const x of p.swaps) by.set(x.front, (by.get(x.front) ?? 0) + 1);
    for (const [id, n] of by) expect(n).toBeLessThanOrEqual(Math.max(1, Math.floor(g.corps.filter((c) => !c.dead && c.reg === id && c.nat === 'SOV').length / 2)));
    expect(new Set(p.swaps.flatMap((x) => [x.fresh.id, x.tired.id])).size).toBe(2 * p.swaps.length);
  }, 300_000);

  it('one press on a row changes that place alone, the one at the head all of them', () => {
    const { g } = war(), p = plan(g), one = p.swaps[0].front, there = p.swaps.filter((x) => x.front === one).map((x) => ({ tired: x.tired.id, back: x.back, fresh: x.fresh.id })), others = p.swaps.filter((x) => x.front !== one).map((x) => ({ id: x.tired.id, reg: x.tired.reg }));
    const of = (id: number): Corps => g.corps.find((c) => c.id === id)!;
    expect(others.length).toBeGreaterThan(0);
    const half = m.reliefHalf(g, true), rows = half.sections[0].rows;
    expect(half.top[0]).toMatchObject({ act: 'moves:relief', ok: true });
    expect(rows.some((r) => r.buttons.some((b) => b.act === `moves:relief:${one}`))).toBe(true);
    const did = m.reliefAct(g, ['moves', 'relief', String(one)]);
    expect(did.ok).toBe(true);
    for (const x of there) { expect(of(x.tired).reg).toBe(x.back); expect(of(x.fresh).reg).toBe(one); }
    for (const x of others) expect(of(x.id).reg).toBe(x.reg);
    expect(m.reliefAct(g, ['moves', 'relief']).ok).toBe(true);
    expect(others.filter((x) => of(x.id).reg !== x.reg).length).toBeGreaterThan(0);
  }, 300_000);

  it('leaves a corps that holds its line, one with a road of its own, and one that came this month where he sent it', () => {
    const { g } = war(1), p = plan(g), n = p.swaps.length, [a, b] = p.swaps;
    expect(n).toBeGreaterThan(2);
    m.holdArmy(g, a.front, true);
    const home = p.swaps.find((x) => x.front !== a.front && x.front !== b.front)!;
    const next = plan(g);
    expect(next.swaps.some((x) => x.tired.id === a.tired.id)).toBe(false);
    g.flags['sendk:SOV'] = 1;
    const line = m.reliefMonth(g, [], [home.tired.id]);
    expect(line).not.toBeNull();
    expect(home.tired.reg).toBe(home.front);
    expect(line!.corps).not.toContain(home.tired.id);
  }, 300_000);

  it('has a row on the chief\'s list, under the class of the corps that wait in the rear', () => {
    const { g } = war(), row = m.reliefRowOf(g)!, p = plan(g);
    expect(row).toMatchObject({ k: 'page:moves', cls: 'rear', n: p.swaps.length, late: true });
    expect(row.t).toBe(`${p.swaps.length} TIRED CORPS CAN BE CHANGED`);
    for (const c of g.corps) if (c.nat === 'SOV') c.str = 1;
    expect(m.reliefRowOf(g)).toBeNull();
    expect(m.reliefHalf(g, true)).toEqual({ top: [], sections: [] });
    expect(m.reliefAct(g, ['moves', 'relief'])).toEqual({ ok: false, note: 'No tired corps can change places there this month.' });
  }, 300_000);

  it('calls fresh corps from farther back when too few stand near', () => {
    const { g } = war(2), near = new Set(plan(g).swaps.map((x) => x.fresh.id));
    const back = new Set(m.planReserves(g)!.now.behind.map((b) => b.region));
    // (Those close behind the front and on the road to it are worn too: only the ones far off are fresh.)
    for (const c of g.corps) if (c.nat === 'SOV' && c.str === 1 && (near.has(c.id) || back.has(c.reg) || m.marchOf(g, c) >= 0)) c.str = 0.6;
    for (let k = 0; k < 8 && plan(g).swaps.length; k++) for (const x of plan(g).swaps) x.fresh.str = 0.6;
    const p = plan(g);
    expect(p.swaps).toHaveLength(0);
    expect(p.wait).toBeGreaterThan(0);
    expect(p.coming.length).toBeGreaterThan(0);
    expect(p.coming.length).toBeLessThanOrEqual(p.wait);
    const did = m.orderRelief(g, p);
    for (const x of did.coming) expect(x.c.reg === x.to || m.marchOf(g, x.c) >= 0).toBe(true);
  }, 300_000);

  it('knows nothing of a war nobody plays', () => {
    const g = m.loadGame(TEXT)!;
    g.human = null;
    expect(m.planRelief(g, null)).toEqual({ swaps: [], coming: [], wait: 0, road: 0 });
  }, 300_000);
});
