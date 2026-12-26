// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

// tc.Speed.LandOnce and tc.Speed.LandQuick (25 December 2026): a war or a save that is opened has its rivers, bridges and
// railways laid, seven tenths of a second on the whole map, though the land is the same in every war on one map. The first
// switch keeps what lies when a second war is opened in a sitting, the second has a first laying done by several workers at
// once. That both give the same map to the byte is Tools/land_quick/run.sh's to show; here what it rests on is held.
const root = 'unreal/TheaterCommand/Source/TheaterCommand/Campaign/';
const read = (f: string) => readFileSync(root + f, 'utf8');
const map = read('CampaignMapActor.cpp');
const header = read('CampaignMapActor.h');
const bridges = read('CampaignBridges.cpp');
const view = read('CampaignView.h');

/** A piece of a source, from its head to the first `end` after it. */
const piece = (text: string, head: string, end = '\n}\n') => {
  const at = text.indexOf(head);
  expect(at, head).toBeGreaterThanOrEqual(0);
  return text.slice(at, text.indexOf(end, at));
};
const setLand = piece(map, 'void ACampaignMapActor::SetLand(');
const waterways = piece(map, 'void ACampaignMapActor::BuildWaterways()');
const railways = piece(map, 'void ACampaignMapActor::BuildRailways()');

describe('tc.Speed.LandOnce: the land kept for a second war of a sitting', () => {
  it('is off as it comes, and then the land is laid every time and nothing is kept', () => {
    expect(map).toMatch(/CVarLandOnce\(\s*TEXT\("tc\.Speed\.LandOnce"\), 0,/);
    expect(setLand).toContain('if (bLandOnce && bLandLaid && SameLand(InLand, LandGiven) && KeepRivers())');
    expect(setLand).toContain('LandGiven = bLandOnce ? InLand : FLandFeatures();');
  });

  it('holds everything the rules say of the land against what they said before', () => {
    const same = piece(map, 'bool SameLand(const FLandFeatures& One', '\n\t}\n');
    for (const kind of ['FLandRiver', 'FLandCrossing', 'FLandRail', 'FLandFeatures']) {
      const lines = [...piece(view, `struct ${kind}\n`, '\n};\n').matchAll(/^\t[\w<>]+ ([^;]+);/gm)].map((m) => m[1]);
      const fields = lines.flatMap((line) => line.split(',').map((name) => name.trim().split(' ')[0]));
      expect(fields.length, kind).toBe({ FLandRiver: 3, FLandCrossing: 4, FLandRail: 3, FLandFeatures: 4 }[kind]);
      for (const field of fields) expect(same, `${kind}.${field}`).toContain(`.${field}`);
    }
  });

  it("owes the bridges and the trees again, as a laying does: they are the war's, not the land's", () => {
    const kept = setLand.slice(0, setLand.indexOf('return;'));
    expect(kept).toContain('bWorksShown = false;');
    expect(kept).toContain('PlantBanks();');
  });

  it('lays the rivers again where their ice, haze or hour cannot be put right in place', () => {
    const keep = piece(map, 'bool ACampaignMapActor::KeepRivers()');
    for (const held of ['bRiverInksFor', 'RiversHazedFor', 'bRiversNightFor', 'RiversDrawnFor == WinterHard', 'TurnRivers()']) expect(keep).toContain(held);
  });
});

describe('tc.Speed.LandQuick: the land laid by several workers at once', () => {
  it('is off as it comes, and at 0 goes river by river and track by track as before', () => {
    expect(map).toMatch(/CVarLandQuick\(\s*TEXT\("tc\.Speed\.LandQuick"\), 0,/);
    expect(waterways).toMatch(/if \(CVarLandQuick\.GetValueOnGameThread\(\) == 0 \|\| Land\.Rivers\.Num\(\) < 2\)\s*\{\s*for \(const FLandRiver& River : Land\.Rivers\)\s*\{\s*LayRiver\(River, All\);/);
    expect(railways).toContain('if (CVarLandQuick.GetValueOnGameThread() == 0)');
    expect(header).toContain('void SeatBridges(bool bNearOnly = false);');
    expect(bridges).toContain('const TArray<FStretch>& Tested = bNearOnly ? InReach : Stretches;');
  });

  it("gives each worker its own river to lay: it adds to nothing of the table's", () => {
    const at = waterways.indexOf('auto LayRiver = ');
    const lay = waterways.slice(at, waterways.indexOf('\n\t};\n', at));
    expect(at).toBeGreaterThan(0);
    expect(lay.length).toBeGreaterThan(2000);
    for (const own of ['RiverPaths', 'RiverBroad', 'RiverHalf', 'RiverCuts', 'RiverPlainInks', 'RiverInkRegions']) expect(lay).not.toMatch(new RegExp(`\\b${own}(\\.|\\[| =)`));
  });

  it("looks for a track's bridges as far as its bend is ever tried", () => {
    // the bend is tried 14 steps of 0.6 to either side, and the reach is that and a hair
    const steps = bridges.match(/for \(int32 Step = 1; Step <= (\d+)[^)]*\)/);
    expect(steps?.[1]).toBe('14');
    expect(bridges).toContain('Was + To * (0.6 * Step)');
    expect(bridges).toContain('const FVector2D Farther(14 * 0.6 + 0.1, 14 * 0.6 + 0.1);');
  });
});
