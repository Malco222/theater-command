// tc.Speed.StraightMesh (the 3D game's land battles): the ground, the trees and hedges, the houses and each settled
// piece of torn ground handed straight to the buffers Unreal draws from, and no longer through its editing format
// (FMeshDescription), which cost 21 ms on average each time a patch of shell holes settled (Normandy on the Mac, 24
// December 2026). The switch ships OFF until the Mac has timed it; held here: off by default, both ways fed the same
// points by one function each, the old way whole behind it, and the engine's own order of calls.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const source = 'unreal/TheaterCommand/Source/TheaterCommand';
const speed = readFileSync(`${source}/Campaign/TheaterSpeed.cpp`, 'utf8');
const battle = readFileSync(`${source}/Battle/LandBattle.cpp`, 'utf8');
const straight = readFileSync(`${source}/Battle/StraightMesh.cpp`, 'utf8');
const between = (text: string, from: string, to: string): string => {
  const a = text.indexOf(from);
  expect(a).toBeGreaterThan(-1);
  const b = text.indexOf(to, a);
  expect(b).toBeGreaterThan(a);
  return text.slice(a, b);
};
// (from their levels on: worked out by one function each for both callers since tc.Speed.QuickField fills them ahead)
const thing = between(battle, 'static TArray<StraightMesh::FLevel> ThingLevels(', 'static UStaticMesh* ShadeMesh(');
const ground = between(battle, 'static TArray<StraightMesh::FLevel> GroundLevels(', 'Which of a battle model\'s triangle corners');

describe('a land battle\'s still meshes handed straight to the drawing buffers', () => {
  it('is off unless asked for, with no row on the ship list until the Mac has timed it', () => {
    expect(speed).toMatch(/CVarStraightMesh\(\s*TEXT\("tc\.Speed\.StraightMesh"\), 0,/);
    expect(readFileSync(`${source}/Release2Ship.cpp`, 'utf8')).not.toContain('tc.Speed.StraightMesh');
  });

  it('gives both ways the same points: one function makes them for each', () => {
    expect(thing.match(/ThingPoint\(M, /g)).toHaveLength(2);
    expect(ground.match(/GroundPoint\(M, /g)).toHaveLength(2);
    for (const made of [thing, ground]) {
      for (const from of ['P.At', 'P.Normal', 'P.Along', 'P.Uv', 'FLinearColor(P.Colour)']) expect(made).toContain(from);
      expect(made).not.toContain('M.Normals');
      expect(made).not.toContain('M.Colours');
    }
  });

  it('keeps the old way whole: with the switch off, or where a level has nothing in it', () => {
    expect(thing).toContain('Descriptions.SetNum(bStraight ? 0 : Of.Levels.Num());');
    expect(thing).toMatch(/if \(!bStraight\)\s*\{\s*Made->BuildFromMeshDescriptions\(Levelled, Params\);/);
    // (filled ahead by tc.Speed.QuickField, or built here by tc.Speed.StraightMesh; neither, and the old way below stands)
    expect(thing).toContain('const bool bStraight = (Filled && StraightMesh::Finish(*Made, MoveTemp(*Filled))) || (TheaterSpeed::StraightMesh() && StraightMesh::Build(*Made, ThingLevels(Of, Tint, U)));');
    expect(ground).toMatch(/if \(\(Filled && StraightMesh::Finish\(\*Made, MoveTemp\(\*Filled\)\)\) \|\| \(TheaterSpeed::StraightMesh\(\) && StraightMesh::Build\(\*Made, GroundLevels\(M, U, Thin\)\)\)\)\s*\{\s*return Made;/);
    expect(ground).toContain('Made->BuildFromMeshDescriptions(Levels, Params);');
    // (Prepare hands back nothing filled, Finish then lays nothing and says so: Build is the two of them)
    const refuse = between(straight, 'bool StraightMesh::Sound(', 'StraightMesh::FFilled StraightMesh::Prepare(');
    expect(refuse).toContain('Level.Corners.Num() < 3');
    // (the third since the dressed sailors: a further set of picture points that doesn't match the points, or more sets than Unreal keeps)
    expect(refuse).toContain('Channel.Num() != Level.Points.Num() || Level.MoreUvs.Num() > 7');
    expect(refuse.match(/return false;/g)).toHaveLength(3); // (no level, one with nothing in it, one short of coordinates)
    expect(straight).toMatch(/FFilled Out;\s*if \(!Sound\(Levels\)\)\s*\{\s*return Out;/);
    const nothing = between(straight, 'bool StraightMesh::Finish(', 'Made.NeverStream = true;');
    expect(nothing).toMatch(/if \(!Filled\.IsValid\(\)\)\s*\{\s*return false;/);
    expect(straight).toMatch(/bool StraightMesh::Build\([^)]*\)\s*\{\s*return Finish\(Made, Prepare\(Levels, Made\.bAllowCPUAccess\)\);\s*\}/);
  });

  it('chooses the levels by distance and drops their shadows as before, whichever way the mesh was made', () => {
    const last = thing.slice(thing.indexOf('if (!bStraight)'));
    expect(last).toContain('Drawn->ScreenSize[L].Default = Share;');
    expect(last).toContain('Section.bCastShadow = false;');
  });

  it('takes the engine\'s own steps in the engine\'s own order', () => {
    const inOrder = (text: string, steps: string[]): void => {
      let at = -1;
      for (const step of steps) {
        const next = text.indexOf(step);
        expect(next, step).toBeGreaterThan(at);
        at = next;
      }
    };
    // (filled first, on whatever thread, since 25 December 2026; then the mesh itself, on the game thread)
    inOrder(between(straight, 'StraightMesh::FFilled StraightMesh::Prepare(', 'bool StraightMesh::Build('),
      ['MakeUnique<FStaticMeshRenderData>()', 'AllocateLODResources(', 'IndexBuffer.TrySetAllowCPUAccess(', 'Fill(', 'Out.Bounds = BoundsOf(Levels[0]);']);
    const finish = straight.slice(straight.indexOf('bool StraightMesh::Finish('));
    inOrder(finish, ['check(IsInGameThread()', 'Made.NeverStream = true;', 'Made.bDoFastBuild = true;', 'Made.SetRenderData(MoveTemp(Filled.Drawn));',
      'InitializeRayTracingRepresentationFromRenderingLODs()', 'Made.InitResources();', 'Drawn.Bounds = ', 'Made.CalculateExtendedBounds();',
      'Drawn.ScreenSize[L].Default', 'Made.CreateBodySetup();', 'InvalidatePhysicsData();', 'GetSectionInfoMap().Set(']);
  });

  it('touches nothing of the game thread\'s while it fills: no mesh, no object, no switch read', () => {
    const fills = straight.slice(straight.indexOf('void Fill('), straight.indexOf('bool StraightMesh::Build('));
    for (const word of ['UStaticMesh&', 'NewObject', 'CVar', 'TheaterSpeed::', 'Made.', 'InitResources']) expect(fills, word).not.toContain(word);
  });
});
