// Release 2: HOLD THIS LINE beside an enemy whose ground does not touch the army's own (round.ts atFront): a town under
// siege, his own or the enemy's, and the month he declares war himself.
//
// The campaign playtest of 22 December 2026: with the rear posted in the first month, a German army at Vienna went on
// holding in December 1942 with three Soviet corps next door in Bohemia and Moravia, round towns that had not fallen
// (the ground keeps its own side's colour while the town holds), and no line of the chief's list named it. And the
// armies posted beside a neighbour stayed quiet for the month in which their own country declared war on it.
import { describe, expect, it } from 'vitest';
import { atWar, createGame } from '../src/campaign/game';
import { sightOf } from '../src/campaign/intel';
import { armyHolds, armyRound, atFront, holdArmy, holdRear, rearToPost, settleStands, wokenArmies } from '../src/campaign/round';
import { loadGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

const TC = (globalThis as any).TC;
const others = (g: any): void => { let guard = 0; while (!humanUp(g) && guard++ < 400) stepAI(g); };

describe('an enemy army next door, on ground that has not changed hands', () => {
  const g = startOpen(createGame(25, 'FRA'));
  others(g); beginHuman(g);
  const a = armyRound(g).find((x) => !x.front && g.regions[x.reg].nb.every((j) => !atFront(g, j)) && g.regions[x.reg].nb.some((j) => g.regions[j].ctrl === 'FRA'))!;
  const next = g.regions[a.reg].nb.find((j) => g.regions[j].ctrl === 'FRA')!;

  it('wakes an army posted in the rear, and is no front while nobody stands there', () => {
    expect(holdArmy(g, a.reg, true)).toBe(a.corps.length);
    expect(settleStands(g)).toEqual([]);
    // (Staged: a German corps marched in round a town that holds out.)
    const e = g.corps.find((c) => c.nat === 'GER' && !c.dead && c.kind === 'inf' && c.town === undefined)!;
    const from = g.regions[e.reg].units;
    from.splice(from.indexOf(e), 1); g.regions[next].units.push(e); e.reg = next;
    expect(g.regions[next].ctrl).toBe('FRA');
    expect(sightOf(g, 'FRA')[next]).toBeTruthy();
    expect(atFront(g, a.reg)).toBe(true);
    expect(settleStands(g)).toEqual([a.reg]);
    expect(armyHolds(g, a.reg)).toBe('none');
    expect(wokenArmies(g)).toEqual([a.reg]);
    // Told again, beside him now, it goes on holding.
    holdArmy(g, a.reg, true);
    expect(settleStands(g)).toEqual([]);
    expect(armyHolds(g, a.reg)).toBe('all');
    // A dead corps is nobody.
    e.dead = true;
    expect(atFront(g, a.reg)).toBe(false);
  });

  it('an army round an enemy town is no rear: HOLD THE REAR leaves it to him', () => {
    // (Staged: the ground under his own army is the enemy's, and every province next door is his. The playtest: five
    // Soviet corps round Yaroslavl in January 1943, told to hold as if they stood in the rear.)
    const h = startOpen(createGame(25, 'FRA'));
    others(h); beginHuman(h);
    expect(rearToPost(h)).toContain(a.reg);
    h.regions[a.reg].ctrl = 'GER';
    expect(h.regions[a.reg].nb.some((j) => atWar(h, 'FRA', h.regions[j].ctrl ?? ''))).toBe(false);
    expect(rearToPost(h)).not.toContain(a.reg);
    expect(holdRear(h)).not.toContain(a.reg);
    // Told to hold on its own card, it holds the ring and is not woken by the town it stands round.
    expect(holdArmy(h, a.reg, true)).toBeGreaterThan(0);
    expect(settleStands(h)).toEqual([]);
    expect(armyHolds(h, a.reg)).toBe('all');
  });
});

describe('the month he declares war himself', () => {
  it('wakes the armies posted beside the country he declares it on, at once', () => {
    TC.start({ human: 'GER', view: 'grand', seed: 7, world: true });
    const g0: any = loadGame(TC.save().text);
    const on = ((TC.view().declare ?? []) as string[]).find((n) => g0.corps.some((c: any) => c.nat === 'GER' && !c.dead && c.kind !== 'fort' && c.town === undefined && !atFront(g0, c.reg) && g0.regions[c.reg].nb.some((j: number) => g0.regions[j].ctrl === n)))!;
    expect(on).toBeTruthy();
    const at: number[] = [...new Set<number>(g0.corps.filter((c: any) => c.nat === 'GER' && !c.dead && c.kind !== 'fort' && c.town === undefined && !atFront(g0, c.reg) && g0.regions[c.reg].nb.some((j: number) => g0.regions[j].ctrl === on)).map((c: any) => c.reg))];
    for (const reg of at) expect(TC.hold(reg, true).holds).toBe('all');
    expect(TC.declare(on).ok).toBe(true);
    const g: any = loadGame(TC.save().text);
    expect(atWar(g, 'GER', on)).toBe(true);
    for (const reg of at) expect(armyHolds(g, reg)).not.toBe('all');
    expect(TC.view().todo.some((x: any) => /THE ENEMY (IS BESIDE|HAS REACHED)/.test(x.t))).toBe(true);
  });
});
