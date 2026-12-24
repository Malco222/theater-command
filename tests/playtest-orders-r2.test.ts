// Two orders that told the player nothing (the campaign playtest's whole wars on Tuesday's joined tree, 22 December
// 2026), through the rules' doorway the 3D game plays by.
//
// 1. Guns sent alone onto empty enemy ground. The rules refuse it (Version 84.2.5, ruling 211(a): guns and engineers
//    follow a fighting corps, they never lead), but the doorway still marked the ground as a place to take, its card
//    promised "March in and take it", and the order moved nobody and said nothing. Britain, September 1942, the Royal
//    Artillery beside Fez; 74 times in five wars.
// 2. A march whose next province is full halted with "the way is closed", the words of a road the enemy has cut.
import { describe, expect, it } from 'vitest';
import { GUNS_ALONE, addCorps, createGame, hasRoom, hostileUnits, placeName, relocate } from '../src/campaign/game';
import { saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, reach, stepAI } from '../src/campaign/turn';
import type { Corps, Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

interface Bridge {
  load(text: string): unknown;
  reach(ids: number[]): { regions: { id: number; cost: number; attack: boolean; take?: boolean }[] };
  takeOutlook(ids: number[], to: number): { order: string } | null;
  lead(ids: number[], to: number): { why?: string };
  move(ids: number[], to: number): { moved: { id: number }[]; note: string };
  take(ids: number[], to: number): { marched: number | boolean; note: string; moved: { id: number }[] };
}
const TC = (globalThis as Record<string, unknown>).TC as Bridge;

function playing(human = 'GER', seed = 3): Game {
  const g = startOpen(createGame(seed, human));
  for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
  beginHuman(g);
  return g;
}
const foot = (c: Corps): boolean => c.nat === 'GER' && !c.dead && c.kind === 'inf' && c.joint === undefined && c.town === undefined && c.ap > 0;
/** A German province with infantry in its field, and Polish ground next door with nobody left in its field. */
function emptyGroundNextDoor(g: Game): { from: Region; to: Region; inf: Corps; guns: Corps } {
  for (const from of g.regions) {
    if (from.ctrl !== 'GER') continue;
    const inf = from.units.find(foot);
    const to = inf ? from.nb.map((j) => g.regions[j]).find((x) => x.ctrl === 'POL') : undefined;
    if (!inf || !to) continue;
    const away = g.regions.find((x) => x.ctrl === 'POL' && x.id !== to.id && !x.nb.includes(from.id))!;
    for (const c of [...hostileUnits(g, to, 'GER')]) relocate(g, c, away);
    if (hostileUnits(g, to, 'GER').length) continue;
    const guns = addCorps(g, 'GER', 'Test artillery', 'art', 2, from.id, {});
    return { from, to, inf, guns };
  }
  throw new Error('no such frontier');
}

describe('guns sent alone onto empty enemy ground are told why they stay (the playtest, 22 December 2026)', () => {
  it('the ground is no place to take for guns alone, no card promises it, and both orders answer in the rules\' words', () => {
    const g = playing();
    const { to, guns } = emptyGroundNextDoor(g);
    TC.load(saveGame(g));
    const mark = TC.reach([guns.id]).regions.find((x) => x.id === to.id);
    expect(mark?.take ?? false).toBe(false);
    expect(TC.takeOutlook([guns.id], to.id)).toBeNull();
    expect(TC.lead([guns.id], to.id).why).toBe(GUNS_ALONE);
    const marched = TC.move([guns.id], to.id);
    expect(marched.moved).toEqual([]);
    expect(marched.note).toBe(GUNS_ALONE);
    const taken = TC.take([guns.id], to.id);
    expect(taken.marched).toBeFalsy();
    expect(taken.note).toBe(GUNS_ALONE);
  });

  it('with infantry beside them the ground is marked, the card stands and they march in together', () => {
    const g = playing();
    const { to, inf, guns } = emptyGroundNextDoor(g);
    TC.load(saveGame(g));
    const ids = [inf.id, guns.id];
    expect(TC.reach(ids).regions.find((x) => x.id === to.id)?.take).toBe(true);
    expect(TC.takeOutlook(ids, to.id)?.order ?? '').not.toBe('');
    expect(TC.lead(ids, to.id).why ?? '').toBe('');
    const taken = TC.take(ids, to.id);
    expect(taken.marched).toBeTruthy();
    expect(taken.moved.map((m) => m.id).sort()).toEqual([...ids].sort());
  });
});

describe('a march ordered to a province that is full says so with the order (the playtest, 22 December 2026)', () => {
  /** A German infantry corps, and German ground of its own beyond this month's reach with nobody hostile about. */
  function farGround(g: Game): { c: Corps; goal: Region } {
    for (const c of g.corps.filter(foot)) {
      const near = reach(g, c);
      const goal = g.regions.find((x) => x.ctrl === 'GER' && x.owner === 'GER' && x.id !== c.reg && !near.has(x.id) && !g.regions[c.reg].nb.includes(x.id) && !hostileUnits(g, x, 'GER').length);
      if (goal) return { c, goal };
    }
    throw new Error('no ground beyond a month');
  }

  // (Re-pinned for the campaign playtest of 24 December 2026: a march to a full province no longer halts short with
  // its order dropped. It ends as near to the place as there is room, and the order says that.)
  it('a kept march to ground with room says only how long; to ground that is full it adds where the march will end', () => {
    const open = playing();
    const a = farGround(open);
    TC.load(saveGame(open));
    const plain = TC.move([a.c.id], a.goal.id).note;
    expect(plain).toMatch(/march to /);
    expect(plain).not.toMatch(/is full as things stand/);

    const g = playing();
    const { c, goal } = farGround(g);
    for (let k = 0; hasRoom(g, goal, c) && k < 12; k++) addCorps(g, 'GER', `Filler ${k}`, 'inf', 1, goal.id, {});
    expect(hasRoom(g, goal, c)).toBe(false);
    TC.load(saveGame(g));
    const note = TC.move([c.id], goal.id).note;
    expect(note).toMatch(/march to /);
    expect(note.endsWith(`${placeName(goal.name, true)} is full as things stand: unless a corps there moves on, the march will end as near to it as there is room.`)).toBe(true);
  });
});
