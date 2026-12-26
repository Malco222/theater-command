// Troops that stand beside the capital guard it from the front before it (release 2; the newcomer's playtest of 26
// December 2026, find A4). Hungary at war with Yugoslavia: seven divisions in Slovakia and at Debrecen "guard your capital"
// for six months, and Transdanubia, before the enemy and beside Budapest, with nobody in it. What is asked:
//
// 1. Such troops go to the capital itself or to a place at the front beside it, where those have room.
// 2. They go nowhere else, however thin another place is.
// 3. With an enemy next door to them, or no room before the capital, they stay, and the page says why.
import { describe, expect, it } from 'vitest';
import { addCorps, atWar, createGame, setWar } from '../src/campaign/game';
import { marchOf } from '../src/campaign/marches';
import { planReserves, sendReserves } from '../src/campaign/reserves';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Corps, Game } from '../src/campaign/types';
import { reserveSections } from '../unreal/TheaterCommand/Rules/moves-page';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

/** Hungary's own month, at war with Yugoslavia, with nobody's troops on its ground nor in the Yugoslav provinces beside it. */
const START = ((): string => {
  const g = startOpen(createGame(7, 'HUN'));
  for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
  beginHuman(g);
  if (!atWar(g, 'HUN', 'YUG')) setWar(g, 'HUN', 'YUG');
  for (const r of g.regions) if (r.ctrl === 'HUN' || r.ctrl === 'YUG' || r.nb.includes(g.byName.Debrecen.id)) { for (const c of r.units) c.dead = true; r.units = []; }
  g.corps = g.corps.filter((c) => !c.dead);
  g.supplyDirty = true;
  return saveGame(g);
})();
const id = (g: Game, name: string): number => g.byName[name].id;
function put(g: Game, nat: string, name: string, divs: number, where: string): Corps {
  const c = addCorps(g, nat, name, 'inf', divs, g.nations[nat].capital, {}), from = g.regions[c.reg], to = g.byName[where];
  from.units.splice(from.units.indexOf(c), 1);
  c.reg = to.id; to.units.push(c); g.supplyDirty = true;
  return c;
}
/** Three corps at Debrecen (one of them the watch on Romania's border), a garrison in Budapest, and the enemy beside Transdanubia. */
function hungary(): { g: Game; three: Corps[] } {
  const g = loadGame(START)!;
  put(g, 'HUN', 'I Corps', 2, 'Budapest');
  put(g, 'YUG', 'First Army', 4, 'Vojvodina');
  put(g, 'YUG', 'Seventh Army', 3, 'Croatia');
  return { g, three: ['V', 'VI', 'VII'].map((n) => put(g, 'HUN', `${n} Corps`, 2, 'Debrecen')) };
}

describe('who guards the capital', () => {
  it('sends the troops beside the capital to the front before it, and the press marches them there', () => {
    const { g, three } = hungary();
    expect(g.byName.Debrecen.nb).toContain(g.nations.HUN.capital);
    const plan = planReserves(g)!, before = new Set([g.nations.HUN.capital, ...g.regions[g.nations.HUN.capital].nb]);
    expect(plan.now.hearth?.corps.size).toBe(3);
    const sent = plan.goals.flatMap((x) => x.send.map((y) => ({ c: y.c, to: x.front.region })));
    expect(sent).toHaveLength(2);
    expect(sent.every((x) => three.includes(x.c))).toBe(true);
    expect(plan.now.stays.filter((x) => x.why === 'border').flatMap((x) => x.corps)).toHaveLength(1);
    expect(sent.every((x) => before.has(x.to))).toBe(true);
    expect(sent.some((x) => x.to === id(g, 'Transdanubia'))).toBe(true);
    expect(sendReserves(g, plan).went).toHaveLength(2);
    expect(three.filter((c) => c.reg === id(g, 'Debrecen') && marchOf(g, c) < 0)).toHaveLength(1);
  }, 120_000);

  it('sends them nowhere but before the capital, and says why the others stay', () => {
    const { g, three } = hungary();
    // (Every place at the front beside Budapest and Budapest itself full, so that none has room for one more.)
    const room = new Set(planReserves(g)!.now.hearth!.near);
    for (const r of room) for (let k = 0; k < 8; k++) put(g, 'HUN', `Line Corps ${r}-${k}`, 3, g.regions[r].name);
    const plan = planReserves(g)!;
    expect(plan.goals.flatMap((x) => x.send).some((y) => three.includes(y.c))).toBe(false);
    expect(plan.close.flatMap((x) => x.send).some((y) => three.includes(y.c))).toBe(false);
    const text = JSON.stringify(reserveSections(g, true));
    expect(text).toMatch(/guards? your capital/);
  }, 120_000);

  it('keeps them where an enemy stands next door to them', () => {
    const { g } = hungary();
    const next = g.byName.Debrecen.nb.map((j) => g.regions[j]).find((r) => r.id !== g.nations.HUN.capital && !g.regions[g.nations.HUN.capital].nb.includes(r.id))!;
    expect(next).toBeDefined();
    next.ctrl = 'YUG';
    put(g, 'YUG', 'Third Army', 3, next.name);
    expect(planReserves(g)?.now.hearth?.corps.size ?? 0).toBe(0);
  }, 120_000);
});
