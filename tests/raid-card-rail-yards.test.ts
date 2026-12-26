// The raid card over a rail yard that nobody defends (the air battle tester's find 20, 26 December 2026): the card promises
// no more than the chance to win something there, which is to cut the line. The staffs' own figure stays as it is.
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';
import { assessAir, forecastAir } from '../src/campaign/air';
import { planRaid, raidTargets, type RaidKind } from '../src/campaign/airwar';
import { loadGame } from '../src/campaign/save';

const TC = (globalThis as unknown as { TC: any }).TC;

describe('the raid card over an undefended rail yard', () => {
  TC.start({ view: 'grand', human: 'UK', from: 60, seed: 5 });
  const g = loadGame(TC.save().text)!;
  const cards = (['bomb', 'night'] as RaidKind[]).flatMap((kind) => raidTargets(g, kind, 'UK').map((t) => {
    const p = planRaid(g, kind, t.id, undefined, 'UK');
    if (p.why || !p.picked.length) return null;
    const fc = forecastAir(g, assessAir(g, p.picked.map((id) => g.airFleets.find((f) => f.id === id)!), kind as 'bomb' | 'night', t.id), kind as 'bomb' | 'night', t.id);
    return { p, fc, works: fc.worth - 300 * ((fc.rail ?? 0) + (fc.ruin ?? 0)) > 1e-9 || !!fc.ruin };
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

  it('leaves the card of a raid on works, and the staffs\' forecast, as they were', () => {
    const works = cards.filter((x) => x!.works && !(x!.p.fog && !x!.p.fog.live));
    expect(works.length).toBeGreaterThan(20);
    for (const x of works) expect(x!.p.success).toBe(x!.fc.success);
  });
});
