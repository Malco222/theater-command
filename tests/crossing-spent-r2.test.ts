// The landing card says when waiting will not help (release 2; the playtest of the Pacific's three rules, 25 December
// 2026, finding D). Off Honshu the danger of a crossing stood at 17 to 22 in 100 for ten months with every American
// fleet on patrol in the worst sea of the way. The card's reckoning names what would make a crossing safer; with his
// fleets there already it named no fleet to send and said nothing more, and a player who waited for a safer month
// lost five carriers waiting. Now the reckoning says so: his fleets within reach already patrol that sea, and waiting
// alone will not make the crossing safer. Words only; nothing is changed, and no danger is reckoned differently.
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
import { afterAll, beforeAll, describe, expect, it } from 'vitest';
import { AIRWAR } from '../src/campaign/air';
import { atWar, createGame } from '../src/campaign/game';
import { crossingAccount, crossingsOf, fleetReach, inPassage, landingRisk, sail, surfaceShips, type CrossingOutlook } from '../src/campaign/navy';
import { startOpen } from '../src/campaign/staff';
import { runTurnAI } from '../src/campaign/turn';
import type { Fleet, Game } from '../src/campaign/types';

// (As tests/crossing-72.test.ts: the fighters stay where the opening months put them.)
const threatBasing = AIRWAR.ai.basing.better;
beforeAll(() => { AIRWAR.ai.basing.better = Infinity; });
afterAll(() => { AIRWAR.ai.basing.better = threatBasing; });

/** A war the computer plays on every side, as it stands once Poland has fallen; every fleet in its harbour. */
const opened = (): Game => {
  const g = startOpen(createGame(3, null));
  for (let k = 0; k < 8 && (k < 2 || g.nations.POL.alive); k++) runTurnAI(g);
  for (const f of g.fleets) if (f.nat === 'GER' || atWar(g, f.nat, 'GER')) sail(g, f, f.home, 'port');
  return g;
};
/** Germany's way to Britain's own shore, as the list of crossings gives it. */
const toBritain = (g: Game): CrossingOutlook => crossingsOf(g, 'GER').find((x) => x.owner === 'UK' && x.home)!;
const cover = (g: Game, z: number): Fleet[] => g.fleets.filter((f) => f.nat === 'GER' && surfaceShips(f) > 0 && !inPassage(f) && fleetReach(g, f).includes(z));

describe('the landing card says when waiting will not help', () => {
  it('while a fleet of his within reach lies elsewhere, the card names it to send and says nothing of waiting', () => {
    const g = opened(), x = toBritain(g);
    expect(x.account.risk).toBeGreaterThan(0.005);
    expect(cover(g, x.account.worst).length).toBeGreaterThan(0);
    expect(x.account.helps.some((h) => h.id === 'sea')).toBe(true);
    expect(x.account.spent).toBeUndefined();
  });

  it('with every fleet of his within reach on patrol there and danger left, it says that waiting alone will not help', () => {
    const g = opened(), x = toBritain(g), z = x.account.worst;
    for (const f of cover(g, z)) expect(sail(g, f, z, 'patrol')).toBe(true);
    const acc = crossingAccount(g, 'GER', x.path, x.to);
    expect(acc.worst).toBe(z);
    expect(acc.risk).toBeGreaterThan(0.005);
    expect(acc.helps.some((h) => h.id === 'sea' || h.id === 'all')).toBe(false);
    expect(acc.spent).toBe(`Your fleets within reach already patrol the ${g.seas[z].name}. Waiting alone will not make this crossing safer; a way by another sea may be.`);
    // (Nothing is reckoned differently: the danger is the landing's own.)
    expect(acc.risk).toBeCloseTo(landingRisk(g, 'GER', x.path, x.to), 12);
    // (And what else would help is still named above it: his enemy's fleets beaten.)
    expect(acc.helps.some((h) => h.id === 'fleets')).toBe(true);
  });

  it('one fleet of his still in harbour within reach, and it is not said: that fleet could still go', () => {
    const g = opened(), x = toBritain(g), z = x.account.worst, all = cover(g, z);
    expect(all.length).toBeGreaterThan(1);
    for (const f of all.slice(1)) expect(sail(g, f, z, 'patrol')).toBe(true);
    expect(crossingAccount(g, 'GER', x.path, x.to).spent).toBeUndefined();
  });

  it('with no fleet of his on that sea at all, nothing "already patrols" it', () => {
    const g = opened(), x = toBritain(g);
    g.fleets = g.fleets.filter((f) => f.nat !== 'GER');
    const acc = crossingAccount(g, 'GER', x.path, x.to);
    expect(acc.risk).toBeGreaterThan(0.005);
    expect(acc.spent).toBeUndefined();
  });

  it('the card prints it under what would make the crossing safer', () => {
    const bridge = readFileSync(new URL('../unreal/TheaterCommand/Rules/campaign-bridge.ts', import.meta.url), 'utf8') as string;
    const at = bridge.indexOf('function accountLines(');
    const body = bridge.slice(at, bridge.indexOf('\n}\n', at));
    expect(body).toContain('if (a.spent) out.push(a.spent);');
    expect(body.indexOf('What would make it safer:')).toBeLessThan(body.indexOf('a.spent'));
  });
});
