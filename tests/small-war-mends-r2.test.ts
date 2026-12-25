// What the small countries' playtest found in the campaign of 26 December's update (25 December 2026; Yugoslavia and the
// Netherlands played by hand on the whole-world map). Its finds on the war from the colonies are in far-exile-r2.test.ts.
//
// 1. The attack card said nothing where the only enemy beside the town an attack empties is the army it beats: that army
//    falls back beside the town and walks in the same month (Zagreb, October 1942).
// 2. MOVE THE ARMY called garrisons that are small by design worn out, every month of the war (Medan, Palembang, Ambon).
// 3. It sent corps down a road that a full province shuts, and they stood before it for good (Serbia, June 1942 on).
// @ts-ignore (node's own module: the test reads a played save from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { addCorps, allied, createGame, fights, removeCorps } from '../src/campaign/game';
import { attacksNow } from '../src/campaign/goodattacks';
import { guardFor, leftEmpty } from '../src/campaign/leftempty';
import { marchOf, orderMarch } from '../src/campaign/marches';
import { RESERVE_STUCK, planReserves, reservesOf, shareOut } from '../src/campaign/reserves';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import { STACK, type Corps, type Game, type Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

interface Page { sections: { heading: string; text: string; rows: { title: string; lines: string[] }[] }[] }
interface Bridge {
  load(text: string): unknown; save(): { text: string }; page(id: string): Page | null;
  previewAttack(ids: number[], to: number, open?: boolean): { empties?: { red: boolean; text: string; label: string; guard: string; ids: number[] } | null } | null;
}
const TC = (globalThis as unknown as { TC: Bridge }).TC;
const lines = (): string[] => TC.page('moves')!.sections.flatMap((s) => [s.text, ...s.rows.flatMap((r) => r.lines)]);

describe('the attack card and the army it beats', () => {
  const save = readFileSync('unreal/TheaterCommand/Tools/map_feel/leftempty-ger-apr1940.save.json', 'utf8') as string;
  /** Germany, April 1940: four corps in Antwerp, and Brussels beside them emptied of the enemy, so that Flanders alone stands against them. */
  const quiet = (): { g: Game; A: Region; F: Region; B: Region; go: Corps[] } => {
    const g = loadGame(save)!, A = g.byName['Antwerp'], F = g.byName['Flanders'], B = g.byName['Brussels'];
    for (const j of A.nb) if (j !== F.id) for (const u of [...g.regions[j].units]) if (!allied(g, u.nat, 'GER')) removeCorps(g, u);
    return { g, A, F, B, go: A.units.filter((c) => c.nat === 'GER' && !c.dead) };
  };

  it('names the town it could walk into, and the guard that would keep it out', () => {
    const { g, A, F, B, go } = quiet();
    expect(F.units.filter((u) => !u.dead && fights(u)).length).toBeGreaterThan(0);
    // (As it was, and as the list of attacks still reads it: nobody else stands beside Antwerp.)
    expect(leftEmpty(g, 'GER', go, F).places).toEqual([]);
    const [p] = leftEmpty(g, 'GER', go, F, undefined, true).places;
    expect([p.region, p.from, p.stay]).toEqual([A.id, [F.id], []]);
    expect(p.beaten).toContain(B.id);
    const plan = guardFor(g, 'GER', go, F, undefined, undefined, undefined, true)!;
    expect(plan.posts[0].stay.length).toBeGreaterThan(0);
    TC.load(saveGame(g));
    const row = TC.previewAttack(go.map((c) => c.id), F.id, true)!.empties!;
    expect(row.text).toMatch(/^If this attack wins, it empties Antwerp: the army you beat can fall back to .*Brussels.*, beside it, and walk in this month\./);
    expect(row.label).toBe('LEAVE A GUARD AT ANTWERP');
    expect(row.guard).toContain('enough to keep out what is left of the army you beat.');
    expect(row.ids.length).toBeLessThan(go.length);
  });

  // (The replay of the mend, the same day: the card was red and the same attack on ATTACKS WORTH MAKING said nothing.)
  it('is told on the list of attacks too, and such an attack is his to call', () => {
    // With four corps two can stay as the guard, and what goes is still a sure attack.
    const four = quiet(), kept = attacksNow(four.g).find((x) => x.at === four.F.id)!;
    expect([kept.sure, kept.guard, kept.round]).toEqual([true, 2, []]);
    // With two the guard would cost him the attack: the row stays, says what a win leaves open, and no press orders it for him.
    const two = quiet();
    for (const c of two.go.slice(2)) removeCorps(two.g, c);
    const x = attacksNow(two.g).find((y) => y.at === two.F.id)!;
    expect([x.sure, x.guard, x.bare, x.round]).toEqual([false, 0, [], [two.A.id]]);
    TC.load(saveGame(two.g));
    expect(lines()).toContain('A win would leave Antwerp empty, and the army you beat can fall back beside it and walk in this month, so it is yours to call.');
  });

  it('keeps quiet where that army has nowhere to come round by, where somebody stays, and for a place that is no town', () => {
    const none = quiet();
    for (const j of none.F.nb) if (none.A.nb.includes(j)) none.g.regions[j].ctrl = 'GER';
    expect(leftEmpty(none.g, 'GER', none.go, none.F, undefined, true).places).toEqual([]);
    const some = quiet();
    expect(leftEmpty(some.g, 'GER', some.go.slice(1), some.F, undefined, true).places.filter((p) => p.beaten)).toEqual([]);
    const field = quiet();
    field.A.vp = 0; field.A.fac = 0; field.A.cap = false;
    expect(leftEmpty(field.g, 'GER', field.go, field.F, undefined, true).places).toEqual([]);
  });
});

const ME = 'FRA';
const START = ((): string => {
  const g = startOpen(createGame(25, ME));
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  beginHuman(g);
  return saveGame(g);
})();
const at = (g: Game, name: string): Region => g.byName[name];
/** September 1939, a French corps in Berry. */
const berry = (): { g: Game; c: Corps } => { const g = loadGame(START)!; return { g, c: addCorps(g, ME, 'Rear Corps', 'inf', 3, at(g, 'Berry').id, {}) }; };
/** Every province round this one filled with corps that stay. */
const ring = (g: Game, r: Region): Corps[] => r.nb.flatMap((j) => { const put: Corps[] = []; while (g.regions[j].units.length < STACK) put.push(addCorps(g, ME, `Wall ${j} ${put.length}`, 'inf', 1, j, {})); return put; });

describe('MOVE THE ARMY and a road that is full', () => {
  it('sends nobody down a road that runs through a province full of troops that stay, and says why', () => {
    const { g, c } = berry(), f = planReserves(g)!.now.room.find((x) => x.weight > 0)!;
    expect(shareOut(g, [c], [f]).goals[0].send[0].c.id).toBe(c.id);
    const wall = ring(g, at(g, 'Berry'));
    const shut = shareOut(g, [c], [f]);
    expect([shut.goals, shut.full, shut.far]).toEqual([[], [], []]);
    expect(shut.jam.map((x) => x.id)).toEqual([c.id]);
    // (Those who could leave themselves are no wall: a rear full of waiting corps empties toward the front.)
    const leaving = shareOut(g, [c, ...wall], [f]);
    expect(leaving.jam).toEqual([]);
  });

  it('counts a corps the staff sent, two months before a full province, among those that wait, and promises no month', () => {
    const { g, c } = berry(), f = planReserves(g)!.now.room.find((x) => x.weight > 0)!;
    c.ap = 0;
    expect(orderMarch(g, c, f.region, true).why).toBeFalsy();
    expect(marchOf(g, c)).toBe(f.region);
    expect(reservesOf(g)!.waiting).not.toContain(c);
    TC.load(saveGame(g));
    expect(lines().join(' ')).toMatch(/Now at Berry\. It is there in about/);
    ring(g, at(g, 'Berry'));
    g.flags[`marchWait:${c.id}`] = RESERVE_STUCK;
    TC.load(saveGame(g));
    expect(lines().join(' ')).toMatch(/It stands still at Berry: .+, next on the road, has no room\./);
    const again = loadGame(saveGame(g))!;
    expect(reservesOf(again)!.waiting.map((x) => x.id)).toContain(c.id);
    // (His own order is his: it stays an order, however long the road is shut.)
    delete g.flags[`marchStaff:${c.id}`];
    expect(reservesOf(loadGame(saveGame(g))!)!.waiting.map((x) => x.id)).not.toContain(c.id);
  });
});

describe('MOVE THE ARMY and small garrisons', () => {
  it('calls a garrison at its own full strength a garrison, and one under half of it worn', () => {
    const { g, c } = berry();
    c.full = 0.2; c.str = 0.2;
    const why = (x: Game): string | undefined => reservesOf(x)!.stays.find((s) => s.corps.some((u) => u.id === c.id))?.why;
    expect(why(g)).toBe('post');
    TC.load(saveGame(g));
    expect(lines()).toContain('1 small garrison guards the place where it stands: Berry.');
    const worn = loadGame(saveGame(g))!;
    worn.corps.find((x) => x.id === c.id)!.str = 0.08;
    expect(why(worn)).toBe('worn');
  });
});
