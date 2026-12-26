// tc.Speed.QuickPlanes (the 3D game's air battles; speed, 26 December 2026). An air battle opens behind its black for as long
// as its aircraft take to make: 5.7 s over Bremen on the MacBook Air (24 December), a second of it the meshes of the new B-17
// and of what can be torn off her. Every such mesh was written in Unreal's editing format first and read back out of it. With
// the switch on its points and triangles go straight into the buffers Unreal draws from (Battle/StraightMesh.h), filled on
// the thread that lays them, so that the game's own thread only hands them over. The same picture: Tools/quick_planes/run.sh
// makes every mesh of all the painted aircraft both ways with the game's own code and holds them against each other to the bit.
//
// With it a painted type's near shape is worked out once for all the shares of the dirt she flies in, not once a share.
//
// Here stands what that rests on in the sources: the switch is off as it comes and has no row; it is asked once a mesh, and the
// mesh is made as it was filled; with it off the lines are the ones before it; one mesh of eight pairs of sheet places read
// only the first; and nothing else of an air battle's aircraft goes through the editing format.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { existsSync, readFileSync, readdirSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand';
const read = (name: string): string => readFileSync(`${root}/Source/TheaterCommand/${name}`, 'utf8');
const hull = read('Battle/AirHull.cpp');
const head = read('Battle/AirHull.h');
const battle = read('Battle/AirBattle.cpp');
const between = (text: string, from: string, to: string): string => {
  const a = text.indexOf(from);
  expect(a, from).toBeGreaterThan(-1);
  const b = text.indexOf(to, a + from.length);
  expect(b, to).toBeGreaterThan(a);
  return text.slice(a, b);
};
const count = (text: string, word: string): number => text.split(word).length - 1;

describe('an air battle\'s aircraft made the quick way', () => {
  it('its switch is off as it comes, beside its code, with no row on the ship list', () => {
    expect(hull).toMatch(/CVarQuickPlanes\(\s*TEXT\("tc\.Speed\.QuickPlanes"\), 0,/);
    expect(read('Release2Ship.cpp')).not.toContain('QuickPlanes');
    expect(read('Campaign/TheaterSpeed.cpp')).not.toContain('QuickPlanes');
    expect(count(hull, 'CVarQuickPlanes.Get')).toBe(1);
    // (read on the painters' threads too)
    expect(between(hull, '\tbool Straight()\n', '\n\t}')).toContain('return CVarQuickPlanes.GetValueOnAnyThread() != 0;');
    expect(head).toContain('bool Straight();');
  });

  it('it is asked once a mesh as it is filled, and the mesh is made as it was filled', () => {
    const levels = between(hull, 'TArray<FHullLevel> LevelsOf(', '\n\t}\n');
    expect(levels).toContain('const bool bStraight = AirHull::Straight();');
    expect(count(hull, 'Straight()')).toBe(2); // (there, and what it is)
    expect(count(hull, 'LevelsOf(')).toBe(4); // (her groups, paint, the far skins, and itself)
    // (nobody lays a level without having asked)
    expect(hull).not.toMatch(/Of\.SetNum\(|Of\.Emplace_GetRef\(/);
    const mesh = between(hull, 'UStaticMesh* HullMesh(', '\nnamespace AirHull');
    expect(mesh).toContain('if (From[0].bStraight)');
    expect(mesh).toContain('StraightMesh::Finish(*Made, MoveTemp(Buffers))');
    expect(mesh).toContain('Made->BuildFromMeshDescriptions(Descriptions, Params);');
    // (what follows is one for both ways: her measure, and from how far each level is drawn)
    expect(mesh.indexOf('SetPositiveBoundsExtension')).toBeGreaterThan(mesh.indexOf('BuildFromMeshDescriptions('));
    expect(count(mesh, 'ScreenSize[L].Default = Share;')).toBe(1);
  });

  it('the buffers are filled where the points are laid, not on the game\'s thread', () => {
    expect(count(hull, 'BuffersOf(')).toBe(4);
    expect(between(hull, 'TSharedPtr<FInkFilled, ESPMode::ThreadSafe> FillOf(', '\n\t}\n')).toContain('Made->Buffers = BuffersOf(Filled);');
    expect(between(hull, 'TSharedPtr<FInkFilled, ESPMode::ThreadSafe> FillInk(', '\n\t}\n')).toContain('Filled->Buffers = BuffersOf(Filled->Of);');
    expect(between(hull, 'TSharedPtr<FFarLaying, ESPMode::ThreadSafe> LayFar(', '\n\t}\n')).toContain('Filled->Buffers.Add(BuffersOf(');
    expect(count(hull, 'StraightMesh::Prepare(')).toBe(1);
    expect(count(hull, 'StraightMesh::Finish(')).toBe(1);
    // (her sheets are 4,096 across: whole numbers for where on them, whole tangents, as the other way asks of the engine)
    expect(hull).toContain('Whole.bFine = true;');
    expect(hull).toContain('Each.bUseFullPrecisionUVs = true;');
    expect(hull).toContain('Each.bUseHighPrecisionTangentBasis = true;');
  });

  it('the copies too, their airscrews\' haze a section of its own, and with the switch off by the same lines as before', () => {
    const still = between(battle, 'static UStaticMesh* StillOf(', '/** The row "flyBombLook" as the battle has it');
    expect(still.indexOf('if (AirHull::Straight())')).toBeGreaterThan(-1);
    expect(still.indexOf('if (AirHull::Straight())')).toBeLessThan(still.indexOf('FMeshDescription D;'));
    expect(still).toContain('HazeStraight(Level, Shape, 1);');
    expect(still).toContain('return BuiltOf(Owner, D, Inks);');
    expect(between(battle, 'static UStaticMesh* HazeStillOf(', '\n\t}\n')).toContain('HazeStraight(Level, Shape, 0);');
    // (the two hazes are one disc)
    const disc = 'const AirScrew::DiscMade Disc = Shape.bCloudVeil ? AirLooks::MakeCloudBlurDisc(Screw.Radius, Screw.Blades, Shape.CloudVeil)';
    expect(count(battle, disc)).toBe(2);
    // (nothing else of the air battle's own file is written in the editing format)
    expect(count(battle, 'BuildFromMeshDescriptions(')).toBe(1);
    expect(count(battle, 'BuiltOf(')).toBe(3);
  });

  it('no paint of an aircraft reads a second pair of sheet places, which the quick way does not keep', () => {
    const content = readFileSync(`${root}/Tools/build_content.py`, 'utf8');
    for (const name of ['build_air_hull', 'build_air_glass', 'build_screw_haze']) {
      const paint = between(content, `def ${name}(`, '\ndef ');
      expect(paint).toContain('new_material(');
      expect(paint).not.toMatch(/coordinate_index\s*=\s*[1-9]/);
    }
    // (the copies' paint is the pieces' own: M_MapSurface and M_AirPaint. Its second pair is the soot's alone, a burnt wreck's)
    const pieces = between(content, 'def build_map_surface(', '\ndef ');
    expect((pieces.match(/coordinate_index\s*=\s*[1-9]/g) ?? []).length).toBe(1);
    expect(between(pieces, 'elif soot:', 'elif walls:')).toContain('coordinate_index=1');
  });

  it('a painted type\'s near shape is worked out for her first share of the dirt and taken over for the others', () => {
    const shape = between(battle, 'FString AAirBattle::ShapeFor(', '\n}\n');
    // (only a type that wears painted sheets, whose near shape is made clean: the dirt is asked for with bGrit && !bSkin)
    expect(shape).toContain('const FString Shared = bGrit && bSkin && AirHull::Straight() ? ShapeKey.Replace(*GritKey, TEXT("|grit")) : FString();');
    expect(shape).toContain('TGuardValue<bool> Dirtied(FMiniatureMesh::bPlaneGrit, bGrit && !bSkin);');
    // (her key less her share of it: everything else that makes a near shape another one is in it still)
    expect(shape).toContain('const FString GritKey = bGrit ? FString::Printf(TEXT("|grit%d"), AirGrit::KeyOf(GritLaw)) : FString();');
    expect(count(shape, 'ShapeKey += GritKey;')).toBe(1);
    // (with the switch off no share is remembered, and one whose first has no far shape is made as before)
    expect(shape).toContain('if (!Shared.IsEmpty() && !bTaken)');
    expect(shape).toContain('Shapes.Contains(*FirstShare) && Shapes.Contains(*FirstShare + TEXT("|far"));');
    // (what was taken out of the first share's is out of it already: nothing is taken out twice)
    for (const taker of ['TakeScrews(Near', 'TakeBay(Near', 'TakeBlurOnly(Near', 'SheenOnto(Near', 'Recoat(Near']) {
      const at = shape.indexOf(taker);
      expect(at, taker).toBeGreaterThan(shape.indexOf('if (!bTaken)\n\t\t\t{\n\t\t\t\tNear = AirParts::ShapeOf(Made, Middle, Fit);'));
      expect(at, taker).toBeLessThan(shape.indexOf('Near.Fit = Fit;'));
    }
    expect(shape).toContain('if (bGlass && !bTaken && AirParts::TakePanes(Near,');
    expect(shape).toMatch(/if \(bGuns && !bTaken\)\s*\{\s*AirParts::TakeGuns\(Near,/);
    // (and a clean model asks for no share: the painter reads which one only for the dirt's own law, used where there is dirt)
    const painter = read('Campaign/CampaignMiniatures.cpp');
    expect(count(painter, 'PlaneGritOwn')).toBe(2);
    expect(painter).toContain('GritLaw.Own = PlaneGritOwn;');
    expect(painter).toContain('const bool bGritNow = bPlaneGrit && Raw->bAircraft');
    const uses = painter.split('\n').filter((line) => /\bGritLaw\b(?!\.(Soot|Film|Lines|Tone|Own) =|\.Marks =|;)/.test(line)).map((line) => line.trim());
    expect(uses).toEqual([
      '+ (bGritNow ? FString::Printf(TEXT("|grit%d"), AirGrit::KeyOf(GritLaw)) : FString())',
      'GritMarks = AirGrit::Lay(GritShape, GritRolesNow, GritLaw);',
      'const AirGrit::Under GritUnder(GritShape, GritRolesNow, GritMarks, GritLaw);',
      'if (GritHere.Clean() && GritLaw.Marks <= 0.0)',
      'AirGrit::Dull(GritLaw, GritInk);'
    ]);
  });

  it('its proof in the cloud runs the game\'s own files over every painted aircraft', () => {
    const run = readFileSync(`${root}/Tools/quick_planes/run.sh`, 'utf8');
    const test = readFileSync(`${root}/Tools/quick_planes/quick_planes_test.cpp`, 'utf8');
    expect(run).toContain('Content/Models/Hull/*.hull');
    expect(run).toContain('-fsanitize=thread');
    for (const word of ['#include "Battle/AirHull.cpp"', '#include "Battle/StraightMesh.cpp"', '#include "cut_stills.inl"', 'TearAside(', 'LaySoot(', 'LayOwn(', 'CutAside(', 'LayFar(', 'StillOf(', 'HazeStillOf(']) expect(test).toContain(word);
    expect(existsSync(`${root}/Tools/air_hull_mesh/hull_stub.h`)).toBe(true);
    expect(readdirSync(`${root}/Content/Models/Hull`).filter((name: string) => name.endsWith('.hull')).length).toBeGreaterThanOrEqual(37);
  });
});
