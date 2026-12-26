// tc.Speed.PaintPatches (the 3D game's campaign map; speed, 26 December 2026). When ground changed hands the map's paint was made
// again in one box round every province that changed: a village in Poland and one in China, and all of Eurasia between them was
// measured, painted and sent to the graphics chip (77 ms at the middle on the map of the whole world and 175 at worst, the Mac's
// logs of 24 December). With the switch on each province is a patch of its own.
//
// That the paint comes out the same, point for point, is played through with these very functions and no engine:
// unreal/TheaterCommand/Tools/paint_patches/run.sh. Here stands what that rests on in the sources: off as it comes and then as
// before; the ground that changed is kept province by province wherever it waits; and the sums the smallest copies are made from
// are dropped by everything else that paints a picture.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand/Source/TheaterCommand';
const at = (file: string): string => readFileSync(`${root}/${file}`, 'utf8');
const map = at('Campaign/CampaignMapActor.cpp');
const header = at('Campaign/CampaignMapActor.h');
const pictures = at('Campaign/CampaignTextures.cpp');
const patches = at('Campaign/PaintPatches.h');
const ground = at('Campaign/CampaignGround.cpp');
const terrain = at('Campaign/CampaignTerrain.cpp');
const cut = (text: string, start: string, end = '\n}\n'): string => {
  expect(text.split(start), start).toHaveLength(2);
  const a = text.indexOf(start);
  return text.slice(a, text.indexOf(end, a) + end.length);
};
const laid = (name: string): string => cut(map, `ACampaignMapActor::${name}(`);

describe('ground that changes hands is painted province by province', () => {
  it('the switch is off as it comes, and is read each time', () => {
    expect(map).toMatch(/TAutoConsoleVariable<int32> CVarPaintPatches\(\s*TEXT\("tc\.Speed\.PaintPatches"\), 0,/);
    expect(map.match(/CVarPaintPatches\./g)!.length).toBe(map.match(/CVarPaintPatches\.GetValueOnGameThread\(\) [!=]= 0/g)!.length);
    expect(at('Release2Ship.cpp')).not.toContain('PaintPatches');
  });

  it('with it off, one box round everything, sent as before', () => {
    const boxes = laid('PaintBoxes');
    expect(boxes).toContain('if (CVarPaintPatches.GetValueOnGameThread() != 0 && Ground.CanPart())');
    expect(boxes).toContain('return TArray<FIntRect>({ FIntRect(I0, J0, I1, J1) });');
    const send = cut(map, '\tvoid SendPaint(UTexture2D* Picture', '\n\t}\n');
    expect(send).toMatch(/if \(CVarPaintPatches\.GetValueOnGameThread\(\) == 0 && Boxes\.Num\(\) == 1\)\s*\{\s*CampaignTextures::UpdateBoxAll\(/);
    // (nothing on the map sends its paint past SendPaint but the ink's own steps, the season's masks and the pictures made whole)
    expect(map.match(/CampaignTextures::UpdateBoxesAll\(/g)).toHaveLength(1);
    // (more provinces than that change only as a war is laid, and then one box is the cheaper way)
    expect(patches).toContain('constexpr int32 MostProvinces = 512;');
  });

  it('a patch reaches as far as the paint can change: the band along a frontier, and the shallows', () => {
    // (the shallows take the colour of the land beside them three points out, and a point more for the grid)
    expect(ground).toMatch(/ShoreRegion = Terrain\.Region;\s*for \(int32 Pass = 0; Pass < 3; \+\+Pass\)/);
    expect(patches).toContain('return FMath::Max(Margin, 4.0 * Cell);');
    expect(laid('SetHolders')).toContain('const double Margin = FCampaignGround::BandReach + 2.0;');
    expect(laid('RepaintBeyond')).toContain('const double Margin = FCampaignGround::BandReach + 2.0;');
    for (const text of [laid('PaintBoxes'), laid('RepaintBeyond')]) {
      expect(text.match(/PaintPatches::OnSheet\(/g)!.length).toBeLessThanOrEqual(text.match(/PaintPatches::Reach\(/g)!.length);
    }
  });

  it('every patch is measured before any is painted', () => {
    const beyond = laid('RepaintBeyond');
    expect(beyond.indexOf('Shape.MeasureFrontiers(Data, Boxes);')).toBeGreaterThan(-1);
    expect(beyond.indexOf('Shape.MeasureFrontiers(Data, Boxes);')).toBeLessThan(beyond.indexOf('Painted.PaintTint(Data, Shape, Boxes);'));
    const holders = laid('SetHolders');
    expect(holders.indexOf('Terrain.MeasureFrontiers(Data, Boxes);')).toBeLessThan(holders.indexOf('Paint.PaintTint(Data, Terrain, Boxes);'));
    // (one box and several are the same code)
    expect(terrain).toContain('MeasureFrontiers(Data, TArray<FIntRect>({ FIntRect(I0, J0, I1, J1) }));');
    expect(ground).toContain('PaintTint(Data, Terrain, TArray<FIntRect>({ FIntRect(I0, J0, I1, J1) }));');
  });

  it('ground that waits to be painted waits province by province', () => {
    expect(header).toMatch(/PaintPatches::FGround HoldersChanged;/);
    expect(header).toMatch(/PaintPatches::FGround SiegesOwed;/);
    expect(header).toMatch(/TArray<FIntRect> InkBoxes;/);
    // (both places where a sheet of the world is painted late take what waits and leave nothing)
    expect(map.match(/= MoveTemp\(Sheet\.HoldersChanged\);\s*Sheet\.HoldersChanged = PaintPatches::FGround\(\);\s*RepaintBeyond\(Changed, &Sheet\);/g)).toHaveLength(2);
  });

  it('a siege whose colour jumps is painted too, and one that came to rest before the others is sent', () => {
    expect(laid('SetHolders')).toMatch(/AddSiegesMoved\(SiegesWere, Sieged\);\s*Sieged\.Add\(SiegesOwed\);\s*SiegesOwed = PaintPatches::FGround\(\);\s*Boxes = PaintBoxes\(Sieged, Margin\);/);
    const moving = laid('UpdateOwnershipPaint');
    expect(moving).toContain('SiegesOwed.Add(Moved);');
    expect(moving).toContain('Boxes = PaintBoxes(SiegesOwed, 2.0);');
  });

  it('the season sends the stripes alone, for the snow is in nothing else', () => {
    const season = laid('SetSeason');
    expect(season).toMatch(/SendPaint\(OccupiedPicture, Paint\.Occupied, Boxes\);\s*if \(CVarPaintPatches\.GetValueOnGameThread\(\) == 0\)\s*\{[^}]*SendPaint\(TintPicture, Paint\.Tint, Boxes\);\s*SendPaint\(ReliefPicture, Paint\.Relief, Boxes\);\s*\}/);
    const paint = ground.slice(ground.indexOf('void FCampaignGround::PaintTint(const FCampaignMapData& Data, const FCampaignTerrain& Terrain, const TArray<FIntRect>& Boxes)'));
    const whole = paint.slice(0, paint.indexOf('\n}\n'));
    // (the snow makes the stripe's mix and its shade, and the stripe goes into Occupied and nowhere else)
    expect(whole.match(/RegionSnow/g)).toHaveLength(2);
    expect(whole.match(/RegionStripe\[Id\]/g)).toHaveLength(1);
    expect(whole).toMatch(/const FSeen Stripe = RegionStripe\[Id\][^;]*;[^;]*;\s*Occupied\[Idx\] = FColor\(ToByte\(Stripe\.R/);
  });

  it('the sums the smallest copies are made from go when a picture is painted any other way', () => {
    for (const name of ['void CampaignTextures::Update(', 'bool CampaignTextures::UpdateFromLevels(', 'void CampaignTextures::UpdateBoxAll(']) {
      expect(cut(pictures, name), name).toContain('ForgetSquares(Texture);');
    }
    const all = cut(pictures, 'void CampaignTextures::UpdateBoxesAll(');
    expect(all).toContain('const FSquares& Squares = FreshSquares(Texture, Pixels, Boxes);');
    // (kept by the picture itself and not by its place in memory, which another may take when it is gone)
    expect(pictures).toContain('TMap<FObjectKey, FSquares> SquaresOf;');
    // (the battles' own way of sending is as it was: from the picture, without the sums)
    expect(cut(pictures, 'void CampaignTextures::UpdateBoxAll(')).toContain('SendLevelBox(Texture, Pixels, Level, A0, B0, A1, B1);');
  });

  it('the proof still finds every line it spoils on purpose', () => {
    const tool = readFileSync('unreal/TheaterCommand/Tools/paint_patches/cut.py', 'utf8');
    const breaks = [...cut(tool, 'BREAKS = {', '\n}\n').matchAll(/^    "([^"]+)": \("([^"]+)", ("(?:[^"\\]|\\.)*"), /gm)];
    expect(breaks.length).toBeGreaterThanOrEqual(19);
    for (const [, name, file, line] of breaks) {
      expect(at(`Campaign/${file}`).split(JSON.parse(line)), name).toHaveLength(2);
    }
  });
});
