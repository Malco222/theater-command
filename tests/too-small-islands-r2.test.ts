// The islands a force is not offered BY SEA for want of room, named at the foot of the army tray (release 2,
// src/campaign/toobig.ts; the Pacific playtest of 24 December 2026, J29 and J43: "The 3-division XV Corps at Yokohama
// did not list Saipan among its beaches at all; only after SPLIT OFF made single divisions did Saipan appear ... The
// reason is told only if you aim at the island"). Words only: the offer itself, and every refusal, is what it was.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });

import { describe, expect, it } from 'vitest';
import { addCorps, createGame, declareWar, men, relocate, removeCorps } from '../src/campaign/game';
import { setBreakUp } from '../src/campaign/breakup';
import { islandOf } from '../src/campaign/islands';
import { landingTargets, whyNotLand, whyNotShip } from '../src/campaign/navy';
import { saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { tooSmallFor, tooSmallLine } from '../src/campaign/toobig';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Corps, Game, Region } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;

/** A whole-world war with a player, at his first month. */
function war(human: string): Game {
  const g = startOpen(createGame(3, human));
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  beginHuman(g);
  return g;
}
function corps(g: Game, nat: string, name: string, at: Region, divs = 1, str = 1): Corps {
  const c = addCorps(g, nat, name, 'inf', divs, at.id, {});
  c.str = str;
  c.ap = c.apMax;
  return c;
}
const at = (g: Game, name: string): Region => g.byName[name];
const clear = (g: Game, r: Region): void => { for (const u of [...r.units, ...(r.garr ?? [])]) removeCorps(g, u); };
const names = (l: { region: Region }[]): string[] => l.map((x) => x.region.name);

describe('the islands a force is not offered by sea for want of room', () => {
  it('are the harbours of his own that a corps too large for them is refused for the quay alone', () => {
    const g = war('USA');
    const honolulu = at(g, 'Honolulu'), wake = at(g, 'Wake'), midway = at(g, 'Midway');
    clear(g, wake); clear(g, midway);
    const big = corps(g, 'USA', 'XIV Corps', honolulu, 3, 1), one = corps(g, 'USA', '24th Division', honolulu, 1, 1);
    expect(men(big)).toBe(45000);
    // The offer leaves both atolls out for the corps, and the island says why only when it is aimed at.
    expect(whyNotShip(g, big, wake)).toBe('Wake has room for one division, about 15,000 men. The XIV Corps has 45,000, too many to go there whole: split it and send a part.');
    expect(whyNotShip(g, one, wake)).toBeNull();
    const list = tooSmallFor(g, [big]);
    expect(names(list)).toEqual(expect.arrayContaining(['Wake', 'Midway']));
    for (const x of list) { expect(islandOf(g, x.region), x.region.name).not.toBeNull(); expect(whyNotShip(g, big, x.region), x.region.name).not.toBeNull(); }
    // Every island named is one a single division of the same port is offered: its room is all that stands in the way.
    for (const x of list) if (x.left >= 15000) expect(whyNotShip(g, one, x.region), x.region.name).toBeNull();
    // A division that fits is told of none; nor is a hand in which one corps can go (the harbour is offered for it).
    expect(tooSmallFor(g, [one])).toEqual([]);
    expect(names(tooSmallFor(g, [big, one]))).not.toContain('Wake');
    // The sentence: the islands by their room in men, then the corps by its card's own figure, then the cure.
    const line = tooSmallLine(g, [big]);
    expect(line).toMatch(/^Not offered for want of room: [A-Z][A-Za-z ]* \(\d{1,2},000 men\)/);
    // (No more than three are named; the rest are counted.)
    expect(line.split(' The XIV Corps')[0]).toMatch(list.length > 3 ? new RegExp(` and ${list.length - 3} more islands?\\.$`) : /\)\.$/);
    expect(line).toMatch(/ The XIV Corps has 45,000: split it and send a part\.$/);
    // Without the split rules no cure is promised.
    setBreakUp(g, false);
    expect(tooSmallLine(g, [big])).toMatch(/ The XIV Corps has 45,000\.$/);
    setBreakUp(g, true);
    // A corps that has moved this month is told of no harbour: it sails nowhere.
    big.ap = 0;
    expect(tooSmallFor(g, [big])).toEqual([]);
    expect(tooSmallLine(g, [big])).toBe('');
  });

  it('are the enemy shores a landing is refused for the room alone, the ground he lost first', () => {
    const g = war('JAP');
    declareWar(g, 'JAP', 'USA');
    const tokyo = at(g, 'Tokyo');
    const big = corps(g, 'JAP', 'XV Corps', tokyo, 3, 1), one = corps(g, 'JAP', '2nd Division', tokyo, 1, 1);
    const shores = landingTargets(g, [one]).filter((r) => islandOf(g, r));
    const list = tooSmallFor(g, [big]);
    // Each shore named is refused the corps for its room and nothing else, and is offered to the division beside it.
    const refused = list.filter((x) => !shores.includes(x.region) ? false : true);
    for (const x of refused) {
      expect(whyNotLand(g, [big], x.region), x.region.name).toMatch(/has room for .* too many to go there whole: split it and send a part\.$/);
      expect(whyNotLand(g, [one], x.region), x.region.name).toBeNull();
    }
    // And every island shore the division could land on that the corps is too large for is in the list: none is passed over.
    for (const r of shores) if (whyNotLand(g, [big], r) !== null) expect(names(list), r.name).toContain(r.name);
    expect(refused.length, 'the scene has an enemy island within a landing\'s reach of Tokyo').toBeGreaterThan(0);
    // A shore that fits the corps whole is not in it.
    for (const r of landingTargets(g, [big])) expect(names(list)).not.toContain(r.name);
  });

  it('is said at the foot of the tray after BY SEA, and listed for the map, and the game is not changed by asking', () => {
    const g = war('USA');
    const honolulu = at(g, 'Honolulu'), wake = at(g, 'Wake');
    clear(g, wake);
    const big = corps(g, 'USA', 'XIV Corps', honolulu, 3, 1);
    relocate(g, corps(g, 'USA', 'Stay', honolulu, 1, 1), honolulu);
    TC().load(saveGame(g));
    const before = TC().save().text;
    // Before BY SEA is pressed the foot says nothing of islands.
    expect(TC().gateLeft([big.id]).line).not.toMatch(/Not offered/);
    const reach = TC().seaReach([big.id]);
    expect(reach.ports).not.toContain(wake.id);
    expect(reach.small).toContain(wake.id);
    const foot = TC().gateLeft([big.id]).line as string;
    expect(foot).toMatch(/Not offered for want of room: .*\. The XIV Corps has 45,000: split it and send a part\.$/);
    // Another hand asked of the foot is told nothing of this one's islands.
    expect(TC().gateLeft([big.id + 1]).line).not.toMatch(/Not offered/);
    expect(TC().save().text).toBe(before);
  });
});
