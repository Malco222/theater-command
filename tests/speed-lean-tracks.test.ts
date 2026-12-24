// tc.Speed.LeanTracks (the 3D game's land battles): the links of a near tank's tracks, posed for her run every frame, are
// sent as their points' places alone, straight into the graphics chip's buffer, and no longer as a whole track through
// Unreal's procedural mesh. The switch ships OFF until the Mac has timed it; held here: off by default, the old way whole
// behind it, and the traps met on the way (a proxy cast to the wrong kind, places written while they are read, a track
// that burns, one that goes back to the old way with links from long ago).
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const source = 'unreal/TheaterCommand/Source/TheaterCommand';
const read = (file: string): string => readFileSync(`${source}/${file}`, 'utf8');
const speed = read('Campaign/TheaterSpeed.cpp');
const land = read('Battle/LandBattle.cpp');
const mesh = read('Battle/LandTrackMesh.cpp');
/** From a text's first words to the first line after them that closes a function. */
const body = (text: string, from: string): string => {
  const a = text.indexOf(from);
  expect(a, from).toBeGreaterThan(-1);
  return text.slice(a, text.indexOf('\n}\n', a));
};
const draw = body(land, 'void ALandBattle::DrawArmour(');

describe('a near tank\'s moving track links sent straight to the graphics chip', () => {
  it('is off unless asked for, with no row on the ship list until the Mac has timed it', () => {
    expect(speed).toMatch(/CVarLeanTracks\(\s*TEXT\("tc\.Speed\.LeanTracks"\), 0,/);
    expect(read('Release2Ship.cpp')).not.toContain('tc.Speed.LeanTracks');
  });

  it('keeps the old way whole: with the switch off, and for a tank that burns, the track goes through its section', () => {
    expect(draw).toContain('if (bLeanTracks && Track && V.Soot <= 0.0 && Track->Takes(Points))');
    const lean = draw.indexOf('Track->Send(Places, Round);');
    const plain = draw.indexOf('Track->Plain();', lean);
    expect(lean).toBeGreaterThan(-1);
    expect(plain).toBeGreaterThan(lean);
    expect(draw.indexOf('Mesh->UpdateMeshSection(0, P,', plain)).toBeGreaterThan(plain);
    // (her soot: back to the old way first, then the colours)
    const soot = draw.slice(draw.indexOf('D.SootShown = V.Soot;'));
    expect(soot.indexOf('Track->Plain();')).toBeGreaterThan(-1);
    expect(soot.indexOf('Track->Plain();')).toBeLessThan(soot.indexOf('Mesh->UpdateMeshSection(Section,'));
  });

  it('gives each point the place its section would have had', () => {
    const at = 'FVector(LinkPoints[I * 3], LinkPoints[I * 3 + 1], LinkPoints[I * 3 + 2]) * UnitsPerMetre;';
    expect(draw.split(at)).toHaveLength(3);
    expect(draw).toContain('(*Places)[I] = FVector3f(At);');
  });

  it('never writes places that somebody still reads', () => {
    expect(body(mesh, 'FLandTrackPlaces ULandTrackMesh::Spare(')).toMatch(/if \(Each\.IsUnique\(\)\)[\s\S]*atomic_thread_fence\(std::memory_order_acquire\);\s*Found = Each;/);
  });

  it('never lets the procedural mesh reach into the lean proxy as if it were its own', () => {
    expect(body(mesh, 'void ULandTrackMesh::SetMeshSectionVisible(')).toMatch(/if \(!bLeanProxy\)\s*\{\s*Super::SetMeshSectionVisible\(Section, bShow\);\s*return;/);
    // (a track is always made as her own kind, and DrawArmour shows and hides her sections through it alone)
    expect(body(land, 'void ALandBattle::MakeBodies(')).toContain('Body.bTrack ? ULandTrackMesh::StaticClass() : UProceduralMeshComponent::StaticClass()');
    expect(draw.match(/->SetMeshSectionVisible\(/g)).toHaveLength(2);
    expect(draw).toMatch(/if \(Track\)\s*\{\s*Track->SetMeshSectionVisible\(Section, bShow\);\s*\}\s*else\s*\{\s*Mesh->SetMeshSectionVisible\(Section, bShow\);/);
  });

  it('goes back to the old way with the links as they stood, its new proxy asked for before the section is written', () => {
    const plain = body(mesh, 'void ULandTrackMesh::Plain()');
    const dirty = plain.indexOf('MarkRenderStateDirty();');
    expect(dirty).toBeGreaterThan(plain.indexOf('Last.Reset();'));
    expect(plain.indexOf('UpdateMeshSection(0, Points,')).toBeGreaterThan(dirty);
  });
});
