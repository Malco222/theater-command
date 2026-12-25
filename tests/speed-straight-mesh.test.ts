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
const thing = between(battle, 'static UStaticMesh* ThingMesh(', 'static UStaticMesh* ShadeMesh(');
const ground = between(battle, 'static UStaticMesh* GroundMesh(', 'Which of a battle model\'s triangle corners');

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
    expect(thing).toContain('Descriptions.SetNum(bStraight ? 0 : Levels.Num());');
    expect(thing).toMatch(/if \(!bStraight\)\s*\{\s*Made->BuildFromMeshDescriptions\(Levelled, Params\);/);
    expect(ground).toMatch(/if \(StraightMesh::Build\(\*Made, Straight\)\)\s*\{\s*return Made;/);
    expect(ground).toContain('Made->BuildFromMeshDescriptions(Levels, Params);');
    const refuse = between(straight, 'bool StraightMesh::Build(', 'Made.NeverStream = true;');
    expect(refuse).toContain('Level.Corners.Num() < 3');
    // (the third since the dressed sailors: a further set of picture points that doesn't match the points, or more sets than Unreal keeps)
    expect(refuse).toContain('Channel.Num() != Level.Points.Num() || Level.MoreUvs.Num() > 7');
    expect(refuse.match(/return false;/g)).toHaveLength(3);
  });

  it('chooses the levels by distance and drops their shadows as before, whichever way the mesh was made', () => {
    const last = thing.slice(thing.indexOf('if (!bStraight)'));
    expect(last).toContain('Drawn->ScreenSize[L].Default = Share;');
    expect(last).toContain('Section.bCastShadow = false;');
  });

  it('takes the engine\'s own steps in the engine\'s own order', () => {
    const build = straight.slice(straight.indexOf('Made.NeverStream = true;'));
    let at = -1;
    for (const step of ['Made.bDoFastBuild = true;', 'Made.SetRenderData(', 'Drawn.AllocateLODResources(', 'IndexBuffer.TrySetAllowCPUAccess(', 'Fill(',
      'InitializeRayTracingRepresentationFromRenderingLODs()', 'Made.InitResources();', 'Drawn.Bounds = ', 'Made.CalculateExtendedBounds();',
      'Drawn.ScreenSize[L].Default', 'Made.CreateBodySetup();', 'InvalidatePhysicsData();', 'GetSectionInfoMap().Set(']) {
      const next = build.indexOf(step);
      expect(next, step).toBeGreaterThan(at);
      at = next;
    }
  });
});
