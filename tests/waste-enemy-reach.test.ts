// The enemy's reach, asked for a few places only (speed, 25 December 2026): src/campaign/marches.ts enemyReach's
// third word, `asked`.
//
// The town plates of the 3D game ask where the enemy's armies in sight could strike next month, to know which of the
// player's towns held by their guard alone are in danger. It was the largest single piece of every picture of the
// war: the full march of every enemy corps in sight, for a handful of towns most of which no enemy is anywhere near.
// With `asked`, a corps too far from every one of those towns to come near within its month is passed over.
//
// That is only right while one thing holds, and this file is its keeper:
//
// 1. A march step never costs less than one week (moveCost), and no arm's own pace is less than one.
// 2. So nothing a corps can reach in a month, and no ground beside what it reaches with a week in hand, lies further
//    off than its weeks, counted in provinces. Looked at for every corps of every country in wars saved at their
//    busiest, with every corps fresh, and again after months played on.
// 3. And so the answer for the places asked about is the same with `asked` and without: for his whole country at
//    once, for each of his provinces alone, and for the towns the plates ask about.
//
// A rule that ever takes something off a march step (a forced march, a general who marches faster) breaks 1 here
// first, and then `asked` has to count the steps anew or be left out.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { moveCost } from '../src/campaign/game';
import { enemyReach } from '../src/campaign/marches';
import { loadGame } from '../src/campaign/save';
import { beginHuman, endHuman, humanUp, reach, stepAI } from '../src/campaign/turn';
import { KIND, type Corps, type Game } from '../src/campaign/types';

const SAVES = [
  'unreal/TheaterCommand/Tools/map_feel/feel3-sov-dec1941.save.json',
  'unreal/TheaterCommand/Tools/map_feel/capitalcard-fra-jun1940.save.json',
  'unreal/TheaterCommand/Tools/general/general-help-pol-dec1942.save.json',
];
const war = (file: string): Game => loadGame(readFileSync(file, 'utf8') as string)!;
/** The player hands his month over, the others play, and his next month opens. */
function nextMonth(g: Game): void {
  endHuman(g);
  let guard = 0;
  while (!humanUp(g) && guard++ < 400) stepAI(g);
  beginHuman(g);
}
/** How many provinces lie between one province and every other, going as a march goes. */
function hopsFrom(g: Game, from: number): Int32Array {
  const hops = new Int32Array(g.regions.length).fill(1 << 30);
  hops[from] = 0;
  let open = [from];
  for (let d = 1; open.length; d++) {
    const next: number[] = [];
    for (const a of open) for (const j of g.regions[a].nb) if (hops[j] > d) { hops[j] = d; next.push(j); }
    open = next;
  }
  return hops;
}
/** A corps' reach with its whole month in hand, as enemyReach asks for it. */
function freshReach<T>(g: Game, c: Corps, read: (ap: number) => T): T {
  const had = c.ap;
  c.ap = Math.max(c.ap, c.apMax ?? c.ap);
  try { return read(c.ap); } finally { c.ap = had; }
}

describe('the rule the short cut rests on', () => {
  it('no arm marches a province in less than a week', () => {
    for (const k of Object.values(KIND)) expect(k.move).toBeGreaterThanOrEqual(1);
  });

  it.each(SAVES)('in %s no step costs less than a week, and no corps ends further off than its weeks', (file) => {
    const g = war(file);
    for (let month = 0; month < 2; month++) {
      let steps = 0, reached = 0, deepest = 0;
      for (const c of g.corps) {
        if (c.dead || c.kind === 'fort') continue;
        for (const j of g.regions[c.reg].nb) { expect(moveCost(g, c, g.regions[j], c.reg)).toBeGreaterThanOrEqual(1); steps++; }
        const hops = hopsFrom(g, c.reg);
        freshReach(g, c, (ap) => {
          const most = Math.ceil(ap);
          for (const [id, r] of reach(g, c)) {
            reached++;
            if (hops[id] > deepest) deepest = hops[id];
            if (hops[id] > most) throw new Error(`${c.name} (${c.nat}) with ${ap} weeks reaches ${g.regions[id].name}, ${hops[id]} provinces off`);
            // (the ground beside a place reached with a week in hand, which enemyReach counts too)
            if (!r.attack && ap - r.cost >= 1) for (const j of g.regions[id].nb) if (hops[j] > most) throw new Error(`${c.name} (${c.nat}) with ${ap} weeks threatens ${g.regions[j].name}, ${hops[j]} provinces off`);
          }
        });
      }
      // (the wars are busy ones: a thousand steps looked at and more, and corps that do go three provinces deep)
      expect(steps).toBeGreaterThan(800);
      expect(reached).toBeGreaterThan(800);
      expect(deepest).toBeGreaterThanOrEqual(3);
      if (month === 0) nextMonth(g);
    }
  }, 240_000);
});

describe('the enemy reach asked for a few places', () => {
  it.each(SAVES)('in %s it answers for those places as the whole reach does', (file) => {
    const g = war(file);
    const me = g.human!;
    const mine = (id: number): boolean => g.regions[id]?.ctrl === me;
    for (let month = 0; month < 3; month++) {
      const whole = enemyReach(g, mine);
      const own = g.regions.filter((r) => r.ctrl === me).map((r) => r.id);
      // His whole country asked about at once: nothing is lost, and nothing comes in another order.
      expect([...enemyReach(g, mine, own)]).toEqual([...whole]);
      // Each province alone, the towns one in three, and none at all.
      for (const id of own) expect(enemyReach(g, mine, [id]).has(id)).toBe(whole.has(id));
      for (let k = 0; k < 3; k++) {
        const some = own.filter((_, i) => i % 3 === k);
        const got = enemyReach(g, mine, some);
        for (const id of some) expect(got.has(id)).toBe(whole.has(id));
      }
      expect(enemyReach(g, mine, []).size).toBe(0);
      // (and the war is one where it matters: the enemy can strike some of his ground, and not all of it)
      if (month === 0) { expect(whole.size).toBeGreaterThan(0); expect(whole.size).toBeLessThan(own.length); }
      // It reads the game and leaves it as it was: every corps keeps the weeks it had.
      const weeks = g.corps.map((c) => c.ap);
      enemyReach(g, mine, own.slice(0, 5));
      expect(g.corps.map((c) => c.ap)).toEqual(weeks);
      if (month < 2) nextMonth(g);
    }
  }, 240_000);
});
