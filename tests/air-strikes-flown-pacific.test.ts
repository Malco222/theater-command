// Strikes on ships flown by the player in the Pacific (release 2, the row flyShips), on the whole-world chart as Japan
// has it on the first day: the American carriers in Midway's waters are fought over Midway's own stage, and a harbour
// with no stage to moor its ships at stays with the staff (tests/air-strikes-flown.test.ts has the open sea).
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });

import { afterEach, expect, it } from 'vitest';
import { syncWings } from '../src/campaign/carriers';
import { setWar } from '../src/campaign/game';
import { raidTargets } from '../src/campaign/airwar';
import { loadGame } from '../src/campaign/save';
import type { Game } from '../src/campaign/types';
import { airTicket, flyKinds, raidGroups } from '../src/battle/air/ticket';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

const TC = (): any => (globalThis as any).TC;
afterEach(() => { flyKinds([]); });

/** Japan's carriers in a sea of the first day's chart, at war with America. */
function carriersIn(sea: string): Game {
  TC().start({ human: 'JAP', view: 'grand', seed: 7, world: true });
  const g = loadGame(TC().save().text)!;
  setWar(g, 'JAP', 'USA');
  const f = g.fleets.find((x) => x.nat === 'JAP' && x.name === 'Mobile Fleet')!;
  f.zone = g.seas.find((s) => s.name === sea)!.id; f.stance = 'patrol'; f.lane = undefined;
  syncWings(g);
  return g;
}

it("the American carriers off Midway: Midway's stage, their own ships on it", () => {
  const g = carriersIn('Midway Waters'), foe = g.fleets.find((x) => x.name === 'Pacific Carrier Fleet')!;
  expect(airTicket(g, 'fleet', foe.id, raidGroups(g, 'fleet', foe.id, 'JAP'), 'JAP').ticket).toBeNull();
  flyKinds(['fleet', 'harbour']);
  const t = airTicket(g, 'fleet', foe.id, raidGroups(g, 'fleet', foe.id, 'JAP'), 'JAP').ticket!;
  expect(t.title).toBe('The strike on the Pacific Carrier Fleet');
  expect(t.place.ships!.stage!.key).toBe('midway');
  expect(t.place.ships!.pieces.filter((p) => p.cls === 'cv').length).toBe(foe.ships.cv);
  expect(t.place.lat!).toBeGreaterThan(20);
  expect(t.place.lat!).toBeLessThan(35);
});

it('Manila has no stage: the staff flies it, and the card says which harbors can be flown', () => {
  const g = carriersIn('Philippine Sea'), manila = raidTargets(g, 'harbour', 'JAP').find((x) => g.regions[x.id].name === 'Manila')!;
  flyKinds(['fleet', 'harbour']);
  const r = airTicket(g, 'harbour', manila.id, raidGroups(g, 'harbour', manila.id, 'JAP'), 'JAP');
  expect(r.ticket).toBeNull();
  expect(r.why).toBe('Your staff flies raids on this harbor. Pearl Harbor and Midway are the harbors you can attack yourself.');
});
