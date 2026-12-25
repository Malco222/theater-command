// What the Mac's pictures of 25 December 2026 showed on the campaign map: a shipyard across a runway, an airfield over the
// sea, one fire that painted all of Berlin red, and rivers paler by night than the fields. The places themselves are held by
// Tools/true_seats/run.sh; here, that every part of the map that asks where an airfield lies is told the same. And names that
// lay across the armies' flags and flags over another country (Tools/map_names), rivers that stopped short of the sea
// (Tools/river_mouths), harbours whose ships lay on the beach (Tools/true_quays) and sea lanes like bars of chalk.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const at = (...path: string[]): string => readFileSync(['unreal/TheaterCommand', ...path].join('/'), 'utf8');
const campaign = (name: string): string => at('Source', 'TheaterCommand', 'Campaign', name);
const map = campaign('CampaignMapActor.cpp');
const seats = campaign('CampaignTrueSeats.cpp');
/** A function of the map, from its first line to the brace that ends it. */
const body = (source: string, name: string): string => {
  const from = source.indexOf(`ACampaignMapActor::${name}(`);
  expect(from, name).toBeGreaterThan(0);
  return source.slice(from, source.indexOf('\n}\n', from));
};

describe('shipyards and airfields with a place of their own', () => {
  it('is on as it comes, with a way back', () => {
    expect(seats).toMatch(/TEXT\("tc\.Map\.TrueSeats"\), 1,/);
    expect(seats).toContain('TheaterTrueSeats=');
  });

  it('the old ones are not drawn beside them', () => {
    const works = body(map, 'ShowBuildings');
    expect(works).toMatch(/if \(!bSeats && Built\.W > 0 && Place\(FVector2D\(-10\.0, 13\.0\), Spot\)\)/);
    expect(works).toMatch(/if \(!bSeats && Built\.Y > 0/);
  });

  it('the marker, the outline and the aircraft lie at the height of the field itself', () => {
    expect(body(map, 'GetAirfieldWorld')).toContain('AirfieldLevels.Find(RegionId)');
    expect(body(map, 'GetAirfieldOutline')).toContain('AirfieldLevels.Find(RegionId)');
    expect(body(map, 'ShowAirfieldSigns')).toContain('FieldRowOf(Each.Region)');
    expect(body(map, 'ShowParkedPlanes')).toContain('const FVector At = Each.At;');
  });

  it('trees of both looks keep off them', () => {
    expect(body(map, 'BuildTrees')).toContain('SeatGroundsNear(');
    expect(campaign('CampaignTrueWoods.cpp')).toContain('SeatGroundsNear(Near)');
  });
});

describe('a burning city and the rivers by night', () => {
  it('is on as it comes', () => {
    expect(map).toMatch(/TEXT\("tc\.Map\.FireGlow"\), 1,/);
  });

  it('the light is laid once where its material shows both sides of a face', () => {
    expect(map).toContain('const bool bOnce = bGlowNear && bFireGlowAdds;');
    const glow = at('Tools', 'build_content.py');
    const made = glow.slice(glow.indexOf('"M_Glow"'));
    expect(made.slice(0, 1500)).toContain('two_sided');
  });

  it('a night colour of the rivers that was set by hand is kept', () => {
    expect(map).toMatch(/&& RiverNightTint == FLinearColor\(7\.0f, 3\.0f, 1\.45f\);/);
  });
});

describe('names under the flags', () => {
  const hud = campaign('CampaignHUD.cpp');
  const lettering = hud.slice(hud.indexOf('class SMapLettering'), hud.indexOf('\n\t};\n', hud.indexOf('class SMapLettering')));

  it('is on as it comes', () => {
    expect(map).toMatch(/TEXT\("tc\.Map\.NamesUnder"\), 1,/);
  });

  it('every letter goes through the one place that cuts it round the flags', () => {
    expect(lettering).toContain('Controller->GetColoursOnScreen(Colours);');
    const write = lettering.indexOf('auto Write = ');
    expect(write).toBeGreaterThan(0);
    const after = lettering.slice(lettering.indexOf('for (const FMapLetter& Each : Letters)', write));
    expect(after).not.toContain('FSlateDrawElement::MakeText(');
    expect(after.match(/\bWrite\(/g)).toHaveLength(2);
  });

  it('every clip that is pushed is popped', () => {
    expect(lettering.match(/\.PushClip\(/g)).toHaveLength(1);
    expect(lettering.match(/\.PopClip\(/g)).toHaveLength(1);
  });

  it('names keep off the armies only while it is on', () => {
    const words = body(map, 'BuildWords');
    expect(words).toContain('const bool bOffArmies = NamesUnderWanted();');
    expect(words).toContain('else if (bOffArmies)');
  });
});

describe('rivers that reach the water', () => {
  const mouths = campaign('CampaignRiverMouths.cpp');

  it('is on as it comes', () => {
    expect(mouths).toMatch(/TEXT\("tc\.Map\.RiverMouths"\), 1,/);
  });

  it('the rivers are carried on before anything asks where they run', () => {
    const land = body(map, 'SetLand');
    expect(land.indexOf('CarryRiversOn();')).toBeGreaterThan(0);
    expect(land.indexOf('CarryRiversOn();')).toBeLessThan(land.indexOf('BuildWaterways();'));
  });

  it('beyond Europe the chart alone says where a river meets the sea', () => {
    const water = body(map, 'BuildWaterways');
    expect(water).toContain('const bool bToChartShore = bRiverBeyond && RiverMouthsWanted();');
    expect(water).toMatch(/if \(!bToChartShore && K > Path\.Num\(\) \/ 2 && GroundAt\(Path\[K\]\.X, Path\[K\]\.Y\) <= 0\.0f\)/);
  });
});

describe('flags that stay over their own army', () => {
  const piece = campaign('ArmyPiece.cpp');

  it('is on as it comes, and is asked where many threads may ask', () => {
    expect(map).toMatch(/TEXT\("tc\.Map\.FlagsHome"\), 1,/);
    expect(body(map, 'FlagsHomeWanted')).toContain('GetValueOnAnyThread()');
  });

  it('the piece and the search for its place hang the flag by the same rule', () => {
    expect(piece).toContain('#include "Campaign/MapStandard.h"');
    expect(piece).toContain('TheaterMapStandard::');
    expect(body(map, 'ArmySpot')).toContain('bFlagHome');
  });
});

describe('harbours along their shore', () => {
  const quays = campaign('CampaignQuays.cpp');
  const miniatures = campaign('CampaignMiniatures.cpp');

  it('is on as it comes', () => {
    expect(quays).toMatch(/TEXT\("tc\.Map\.TrueQuays"\), 1,/);
  });

  it('every town of the map is asked for its quay after the old search, which the studio leaves out', () => {
    const site = body(map, 'FillTownSite');
    const seated = site.indexOf('SeatQuay(');
    expect(seated).toBeGreaterThan(site.lastIndexOf('LookForShore('));
    expect(site.slice(0, seated)).toContain('if (TrueQuaysWanted())');
    expect(map).toContain('Site.bQuayLow = false;');
  });

  it('a ship with no water of its own is not built', () => {
    expect(campaign('CampaignMiniatures.h')).toMatch(/int32 Berths = 3;/);
    expect(miniatures).toContain('Site.Berths');
  });
});

describe('sea lanes as fine lines', () => {
  const numbers = (name: string): number[] => {
    const list = map.match(new RegExp(`${name}\\[\\] = \\{([^}]*)\\}`));
    expect(list, name).not.toBeNull();
    return list![1]!.split(',').map((each) => Number.parseFloat(each));
  };

  it('is on as it comes', () => {
    expect(map).toMatch(/TEXT\("tc\.Map\.FineLanes"\), 1,/);
  });

  it('a dash is about two to three pixels broad at every height it is drawn finer', () => {
    const breadths = numbers('LaneBreadths');
    const nearer = numbers('LaneNearer');
    expect(breadths).toHaveLength(nearer.length + 1);
    expect(breadths[0]).toBe(1);
    const broad = body(map, 'ShowLanes').match(/bTrade \? 0\.24 : (0\.3), /);
    expect(broad).not.toBeNull();
    /** A sea lane's dash in pixels of a picture 1,600 wide, the eye so far off (0.00037 of the distance to a pixel, ten units to a map unit). */
    const pixels = (weight: number, away: number): number => (2 * 0.3 * 10 * breadths[weight]!) / (0.00037 * away);
    nearer.forEach((away, weight) => {
      expect(pixels(weight, away)).toBeLessThan(3.2); // (the broader one, just before the finer takes over)
      expect(pixels(weight + 1, away * 1.06)).toBeGreaterThan(1.6); // (the finer one, as far off as it is kept)
    });
    expect(pixels(breadths.length - 1, 1300)).toBeLessThan(3.2); // (closer than the closest look of the Mac's pictures)
  });

  it('one breadth is shown at a time, and the height is asked every frame', () => {
    expect(body(map, 'UpdateLanes')).toContain('LanesMesh->SetMeshSectionVisible(Section, Section == Weight);');
    expect(map.match(/\n\tUpdateLanes\(CameraDistance\);/g)).toHaveLength(1);
    // (a still model must never have a section hidden: Campaign/TheaterStillMesh.h)
    expect(map).toContain('LanesMesh = MakeMesh(TEXT("Lanes"), false);');
  });
});
