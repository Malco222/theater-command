// The campaign map's fleets sail like ships (release 2: tc.Map.ShipWay, tc.Map.ShipRide, tc.Map.ShipSmoke; Brian, 25 December
// 2026, of ships at sea: "Make the waves dynamic hitting the hull", "So it just isn't gliding"). The course, the lean, the
// swell and the smoke themselves are proved with the game's own code by Tools/ship_way, ship_ride and ship_smoke. Here: that
// the three are on by his pick of 26 December ("Sail like real ships"), that nothing is drawn differently without them, and
// that the Mac's steps and notes ask for things that are there.
import { describe, expect, it } from 'vitest';
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { existsSync, readFileSync } from 'node:fs';

const at = (...path: string[]): string => readFileSync(['unreal/TheaterCommand', ...path].join('/'), 'utf8') as string;
const campaign = (name: string): string => at('Source', 'TheaterCommand', 'Campaign', name);
const map = campaign('CampaignMapActor.cpp');
const piece = campaign('ArmyPiece.cpp');
const models = campaign('CampaignMiniatures.cpp');
const list = at('Source', 'TheaterCommand', 'Release2Ship.cpp');

describe('the three switches', () => {
  for (const [row, name, file] of [['shipway', 'ShipWay', map], ['shipride', 'ShipRide', piece], ['shipsmoke', 'ShipSmoke', map]] as const) {
    it(`${row} is on by his pick on the ship list, which says what it does, and off in the game by itself`, () => {
      expect(file).toMatch(new RegExp(`TEXT\\("tc\\.Map\\.${name}"\\), 0,`));
      expect(list).toMatch(new RegExp(`\\{ TEXT\\("${row}"\\), EKind::Variable, TEXT\\("[^"]+"\\), TEXT\\("(?:[^"\\\\]|\\\\.)+ Off: [^"]+"\\), TEXT\\("tc\\.Map\\.${name}"\\), true, TEXT\\("[^"]*ON by Brian's pick`));
      expect(file).toContain(`TEXT("Theater${name}")`);
    });
  }
});

describe('a ship that rides', () => {
  it('is a still model of her own, as every body without a wake is, and is only ever moved or shaded as a whole', () => {
    expect(piece).toMatch(/UProceduralMeshComponent\* HullMesh = TheaterSpeed::PieceStill\(\)\s*\? static_cast<UProceduralMeshComponent\*>\(UTheaterStillMesh::Make\(this, TEXT\("Hull"\)\)\)\s*: NewObject<UProceduralMeshComponent>/);
    const asked = [...piece.matchAll(/HullMesh->(\w+)\(/g)].map((m) => m[1]);
    // (a still model must never be asked to show, hide or change a section after it is made: TheaterStillMesh.h)
    expect(asked).not.toContain('SetMeshSectionVisible');
    expect(asked).not.toContain('UpdateMeshSection');
    expect(asked.filter((a) => a === 'CreateMeshSection')).toHaveLength(1);
  });
});

describe('the wake of a turn', () => {
  it('has the corner taken out of it before a point of it is laid on the water', () => {
    const bend = piece.slice(piece.indexOf('void AArmyPiece::BendWake('), piece.indexOf('void AArmyPiece::StraightenWake('));
    const seen = bend.indexOf('LookAstern('), eased = bend.indexOf('EaseHeads(Astern, 2.0 * WakeStiff * Scale)'), laid = bend.indexOf('::Trail(Astern');
    expect(seen).toBeGreaterThan(0);
    expect(eased).toBeGreaterThan(seen);
    expect(laid).toBeGreaterThan(eased);
  });

  it('stays on the water where it lies as she comes to rest, and goes while the one she lies with comes', () => {
    const came = piece.slice(piece.indexOf('if (Progress >= 1.0)'), piece.indexOf('bool AArmyPiece::CarriedWithWeight()'));
    expect(came).toContain('if (bCourse && BentProgress >= 0.0 && !bRemoveOnArrival)');
    expect(came.indexOf('WakeLingers = 0.0;')).toBeLessThan(came.indexOf('StraightenWake();'));
    expect(piece).toContain('if (!bRides && !bSways && !bOnFoot && !bFoams)'); // (she is ticked until it is gone)
    const back = piece.slice(piece.indexOf('void AArmyPiece::StraightenWake()'), piece.indexOf('bool AArmyPiece::LingerWake('));
    // (sent on or taken up before it has gone: both wakes are again as they were built)
    for (const kept of ['WakeInks[0]', 'WakeInks[1]', 'WakeAtRest', 'WakeLingers = -1.0;']) expect(back).toContain(kept);
    // (made again or shown at another size before it has gone: it lies where it lay, and as much of it is left)
    const made = piece.slice(piece.indexOf('void AArmyPiece::Rebuild('), piece.indexOf('void AArmyPiece::ApplyStandard()'));
    expect(made).toMatch(/if \(Lingered >= 0\.0 && !bMarching\)\s*\{\s*WakeLingers = Lingered;\s*WakeGoneShown = -1\.0;\s*BendWake\(BentRan, BentBows, -1\.0\);\s*LingerWake\(0\.0\);/);
    expect(made).toMatch(/SetActorScale3D\(FVector\(Size\)\);\s*ApplyStandard\(\);\s*if \(WakeLingers >= 0\.0\)\s*\{\s*BendWake\(BentRan, BentBows, -1\.0\);/);
  });

  it('leaves the sterns straight and bends away from there, so that the ships inside a turn have no corner behind them', () => {
    expect(campaign('ShipWay.h')).toContain('inline constexpr double WakeComesAway = 3.0;'); // (Tools/ship_way/run.sh holds the sharpest corner under 18 degrees a unit)
  });
});

describe('funnel smoke', () => {
  const smoke = map.slice(map.indexOf('if (ShipSmokeWanted())'), map.indexOf('DrawSmear(PuffAt, PuffRuns'));

  it('is a heap of the painted billows where the towns have them, and the soft plume of before where they do not', () => {
    const heap = smoke.indexOf('if (bBillows)'), old = smoke.indexOf('for (int32 PuffIndex = 0;');
    expect(heap).toBeGreaterThan(0);
    expect(old).toBeGreaterThan(heap);
    expect(smoke.slice(heap, old)).toMatch(/NewHeap\(PlumeTop\);\s*TheaterShipSmoke::Heap\(Steam, PlumeBillows, PlumeGirth, Now, PlumeSeed,/);
    expect(smoke.slice(heap, old).trimEnd().endsWith('continue;\n\t\t\t\t\t\t}')).toBe(true);
    expect(smoke.slice(old)).not.toContain('bBillows');
  });

  it('keeps within what the fleets may take of the map\'s smoke, either way', () => {
    expect(smoke).toContain('bBillows ? FleetPuffs + PlumeBillows > TheaterShipSmoke::MostBillows : FleetPuffs + PlumePuffs > TheaterShipSmoke::MostPuffs');
    const most = Number(campaign('ShipSmoke.h').match(/constexpr int MostBillows = (\d+);/)![1]);
    const room = Number(map.match(/const int32 MostBillows = (\d+);/)![1]);
    expect(most * 2).toBeLessThan(room * 0.5); // (a billow is at most two pictures at once but for a moment)
  });
});

describe('broken water at the bows', () => {
  it('needs the new sea and ships that ride: the map says so as it takes that sea\'s paint, and without both every wake is as it was', () => {
    expect(campaign('CampaignMiniatures.h')).toContain('static inline bool bWindSea = false;');
    expect(map.split('bWindSea')).toHaveLength(2);
    const sea = map.indexOf('bTrueSea = true;'), said = map.indexOf('FMiniatureMesh::bWindSea = bTrueSea && AArmyPiece::ShipsRide();');
    expect(said).toBeGreaterThan(sea);
    expect(map.slice(sea, said)).not.toContain('SeaMaterial = ');
    const asked = map.indexOf('if (AArmyPiece::ShipsRide())', sea);
    expect(asked).toBeGreaterThan(sea);
    for (const name of ['Centre', 'Contrast', 'Sharp']) expect(map.slice(asked, said)).toContain(`TrueSea::Wake${name}`);
    const wake = models.slice(models.indexOf('void FMiniatureMesh::LayWake('), models.indexOf('void FMiniatureMesh::AirFleet('));
    // (since 26 December 2026 shorter, thinner and more broken there: they read as two straight beams)
    expect(wake).toContain('(bWindSea ? 0.62 * FMath::Min(1.0, 1.2 * Reach) : 1.0) * Long / FMath::Cos(Open)');
    expect(wake).toContain('bWindSea ? 0.20 + 0.26 * Share : 0.09 + 0.07 * Share');
    expect(wake).toContain('0.92, bWindSea ? 0.22 + 0.16 * Chance2 : 1.0, Row == 1 ? (bWindSea ? 3.8 - 1.2 * Chance : 1.0) * Strength * Fade * Peak[Column] : 0.0');
    expect(wake.split('bWindSea')).toHaveLength(6); // (those four, and the bow wave)
    expect(models.split('bWindSea')).toHaveLength(6);
  });
});

describe('what the Mac is asked to do', () => {
  const notes = at('Tools', 'map_feel', 'NOTES-shipsail.md');
  const steps = at('Tools', 'map_feel', 'shipsail.steps.txt');
  const orders = steps.split('\n').filter((l) => l && !l.startsWith('#'));
  const chart = JSON.parse(readFileSync('src/generated/campaign-map.json', 'utf8') as string) as { regions: { name: string }[] };

  it('numbers every step above it, looks only at places on the map and sends only to seas on it', () => {
    expect(orders).toHaveLength(15);
    for (let i = 4; i <= 13; i++) expect(steps).toMatch(new RegExp(`^# 0*${i}(-\\d+)?: `, 'm'));
    const known = new Set(chart.regions.map((r) => r.name));
    for (const order of orders.filter((l) => /^(look-at|pan-zoom)\t/.test(l))) {
      const [, name] = order.match(/^[\w-]+\t(.+) (near|middle|far)$/)!;
      expect([name, known.has(name)]).toEqual([name, true]);
    }
    const words = readFileSync('src/generated/campaign-map.json', 'utf8') as string;
    for (const order of orders.filter((l) => l.startsWith('order-sea\t'))) expect(words).toContain(`"${order.split('\t')[1]}"`);
  });

  it('names the launch words, the numbers to try and the proofs that are there', () => {
    expect(notes).toContain('`shipsail.steps.txt`');
    for (const word of ['TheaterShipWay', 'TheaterShipRide', 'TheaterShipSmoke', 'TheaterTrueSea']) expect(notes).toContain(`-${word}`);
    for (const [, name] of notes.matchAll(/`(?:-TheaterSet=)?(tc\.Map\.\w+)/g)) expect(map + piece).toContain(`TEXT("${name}")`);
    for (const [, tool] of notes.matchAll(/`(Tools\/\w+\/run\.sh)`/g)) expect(existsSync(`unreal/TheaterCommand/${tool}`)).toBe(true);
  });
});
