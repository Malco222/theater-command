// A truce and the objectives it shuts, and ground worth wanting in Anything goes (release 2; the late wars' third round,
// 26 December 2026). Britain in Anything goes signed Canada's peace in September 1940 with "The ground you want", a
// Canadian province by the end of 1941, still open: nothing said that the truce outlasts it, and the month after, NEXT AIM
// named that very province. Italy, that had bought its peace with Benghazi, was told to march on Tripoli. And the ground
// itself was Ungava, an empty forest.
//
// 1. PEACE TALKS says, before he signs, which objective asks for a place the other side keeps longer than the campaign runs.
// 2. With the truce, the objectives page says until when his word binds him, and no aim names ground behind it.
// 3. The ground a country wants is a town of worth of the same neighbour wherever it is strong enough to go that deep.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { aimView, judgeAims, layAim, setNextAim } from '../src/campaign/aims';
import { addCorps, atWar, capture, createGame, removeCorps, setWar } from '../src/campaign/game';
import { goalOf } from '../src/campaign/goals';
import { SANDBOX, mapStrength } from '../src/campaign/noscript';
import { PARLEY, parleyAsk, parleyMonth, parleySigns, setParley, truceBars, truceStands } from '../src/campaign/parley';
import { setNoscript } from '../src/campaign/sandbox';
import { quarrelOf } from '../src/campaign/sandgoals';
import { saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { turnToDate } from '../src/core/ticket';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';

const TC = (globalThis as unknown as { TC: { load(text: string): unknown; page(id: string): unknown } }).TC;
/** Every word of a page. */
const words = (g: Game, id: string): string => { TC.load(saveGame(g)); return JSON.stringify(TC.page(id)); };

function seated(nat: string, seed = 17): Game {
  const g = startOpen(createGame(seed, nat));
  g.flags.hist = 5;
  setNoscript(g, true);
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  setParley(g, true);
  beginHuman(g);
  return g;
}
/** Bolivia at war with the neighbour whose ground it wants, a plain province of it taken and held, its army beaten and ready to sign. */
function winning(): { g: Game; foe: string; ground: string } {
  const g = seated('BOL'), { foe, ground } = quarrelOf(g, 'BOL')!;
  if (!atWar(g, 'BOL', foe)) { setWar(g, 'BOL', foe); g.flags[`war:BOL:${foe}`] = g.turn; }
  const plain = g.regions.filter((r) => r.ctrl === foe && !r.cap && !r.vp && r.name !== ground).sort((a, b) => Number(b.nb.some((j) => g.regions[j].ctrl === 'BOL')) - Number(a.nb.some((j) => g.regions[j].ctrl === 'BOL')) || a.id - b.id)[0];
  for (const c of [...plain.units, ...(plain.garr ?? [])]) if (c.nat !== 'BOL') removeCorps(g, c);
  capture(g, plain, 'BOL');
  addCorps(g, 'BOL', 'Army of the frontier', g.corps.find((c) => c.nat === 'BOL' && !c.dead && c.kind !== 'fort')!.kind, 4, plain.name, {});
  for (const c of g.corps) if (c.nat === foe && !c.dead) c.str = 0.15;
  for (let i = 0; i < PARLEY.sand.months + 1; i++) { g.turn++; parleyMonth(g); }
  return { g, foe, ground };
}

describe('a truce and the objectives it shuts', () => {
  it('is told before he signs, and stands on the objectives page and in no aim after', () => {
    const { g, foe, ground } = winning(), title = goalOf(g, 'BOL', 'short')!.title;
    expect(goalOf(g, 'BOL', 'short')!.own).toEqual([ground]);
    expect(parleySigns(g, foe)).toBe(true);
    const mind = new RegExp(`Mind your objective ."${title}.": it asks for (the )?${ground}, which `);
    expect(words(g, 'peace')).toMatch(mind);
    // (A truce that ends in time costs nothing: the same peace, the campaign's last month beyond it.)
    const early = SANDBOX.goals.short.month;
    try { SANDBOX.goals.short.month = g.turn + PARLEY.truce + 1; expect(words(g, 'peace')).not.toMatch(mind); } finally { SANDBOX.goals.short.month = early; }
    // The aim at that very ground, before the peace and after it.
    setNextAim(g, true);
    g.flags[`aim:no:${g.byName[ground].id}`] = 0;
    expect(parleyAsk(g, foe).ok).toBe(true);
    expect(truceBars(g, 'BOL', foe)).toBe(true);
    expect(truceStands(g, 'BOL', foe)).toBe(PARLEY.truce);
    expect(words(g, 'goals')).toContain(`You have a truce with it until ${turnToDate(g.turn + PARLEY.truce).label}.`);
    for (let k = 0; k < 6; k++) { layAim(g, 'BOL'); expect(JSON.stringify(aimView(g, 'BOL'))).not.toContain(ground); g.turn++; judgeAims(g, 'BOL'); }
  }, 600_000);
});

describe('the ground a country wants in Anything goes', () => {
  it('is a town of worth wherever its strength reaches one, and always the same neighbour\'s', () => {
    let poor = 0, all = 0;
    for (const seed of [1, 12]) {
      const g = seated('UK', seed);
      for (const nat of Object.keys(g.nations)) {
        const q = g.nations[nat].alive ? quarrelOf(g, nat) : null;
        if (!q) continue;
        const r = g.byName[q.ground], worth = r.vp > 0 || r.fac > 0 || !!r.oil;
        expect(r.first ?? r.owner, `${nat} ${q.ground}`).toBe(q.foe);
        all++;
        if (!worth) poor++;
        // A power never plays its first campaign for empty ground while that neighbour has a town that is not its capital.
        if (mapStrength(g, nat) >= 1.5 * SANDBOX.goals.deep && g.regions.some((x) => (x.first ?? x.owner) === q.foe && !x.cap && (x.vp > 0 || x.fac > 0 || !!x.oil))) expect(worth, `${seed} ${nat} wants ${q.ground}`).toBe(true);
      }
    }
    expect(all).toBeGreaterThan(80);
    expect(poor / all).toBeLessThan(0.35);
  }, 600_000);
});
