// The raid card over a rail yard that nobody defends (the air battle tester's find 20, 26 December 2026): the card promises
// no more than the chance to win something there, which is to cut the line. The staffs' own figure stays as it is.
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { assessAir, forecastAir } from '../src/campaign/air';
import { planRaid, raidTargets, shownChance, type RaidKind } from '../src/campaign/airwar';
import { airTicket } from '../src/battle/air/ticket';
import { airBattle } from '../src/battle/air/sim';
import { loadGame } from '../src/campaign/save';

const TC = (globalThis as unknown as { TC: any }).TC;

describe('the raid card over an undefended rail yard', () => {
  TC.start({ view: 'grand', human: 'UK', from: 60, seed: 5 });
  const g = loadGame(TC.save().text)!;
  const cards = (['bomb', 'night'] as RaidKind[]).flatMap((kind) => raidTargets(g, kind, 'UK').map((t) => {
    const p = planRaid(g, kind, t.id, undefined, 'UK');
    if (p.why || !p.picked.length) return null;
    const fc = forecastAir(g, assessAir(g, p.picked.map((id) => g.airFleets.find((f) => f.id === id)!), kind as 'bomb' | 'night', t.id), kind as 'bomb' | 'night', t.id);
    return { kind: kind as 'bomb' | 'night', id: t.id, p, fc, works: fc.worth - 300 * ((fc.rail ?? 0) + (fc.ruin ?? 0)) > 1e-9 || !!fc.ruin };
  }).filter((x) => !!x));

  it('says no more than the chance to cut the line or shoot somebody down', () => {
    const yards = cards.filter((x) => !x!.works && x!.fc.foeLoss < 0.1 && !(x!.p.fog && !x!.p.fog.live));
    expect(yards.length).toBeGreaterThan(20);
    for (const x of yards) expect(x!.p.success).toBeLessThanOrEqual(x!.fc.rail! + x!.fc.foeLoss + 1e-9);
    // It was well over that on some of them, and the words go with the figure.
    const low = yards.filter((x) => x!.fc.success > x!.p.success + 0.1);
    expect(low.length).toBeGreaterThan(5);
    for (const x of low) if (x!.p.success < 0.2) expect(x!.p.verdict).toBe('Very likely to fail');
  });

  it('and the battle opens at the same figure', () => {
    const yards = cards.filter((x) => !x!.works && x!.fc.success > x!.p.success + 0.1).slice(0, 12);
    expect(yards.length).toBeGreaterThan(5);
    let flown = 0;
    for (const x of yards) {
      const t = airTicket(g, x!.kind, x!.id, x!.p.picked, 'UK', { ships: false }).ticket;
      if (!t) continue;
      flown++;
      // (What the battle knows of the defence may be more than the card under fog does: held to the forecast behind it.)
      const at = shownChance(x!.kind, x!.fc);
      expect(t.place.chance).toBeCloseTo(at, 6);
      expect(airBattle(structuredClone(t), { show: false }).staffChance()).toBeCloseTo(at, 2);
    }
    expect(flown).toBeGreaterThan(3);
  });

  it('is never a figure below nothing, however heavy the guns', () => {
    const fc = { ...cards.find((x) => !x!.works)!.fc, success: 0.001, rail: -0.001, ruin: 0, worth: -0.6, foeLoss: 0 };
    expect(shownChance('bomb', fc)).toBe(0);
  });

  it('leaves the card of a raid on works, and the staffs\' forecast, as they were', () => {
    const works = cards.filter((x) => x!.works && !(x!.p.fog && !x!.p.fog.live));
    expect(works.length).toBeGreaterThan(20);
    for (const x of works) expect(x!.p.success).toBe(x!.fc.success);
  });
});
