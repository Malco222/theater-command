// tc.Speed.LeanFoam and tc.Speed.SwimmersMoved (the 3D game's sea battles). The first: the foam round the ships, worked out
// anew for each picture, written once as the graphics chip holds it and no longer sent through Unreal's procedural mesh, and
// (2) worked out over the spare cores. The second: of the men in the water only their places sent when they move. Both ship OFF
// until the Mac has timed them. That the foam is the same to the last bit is Tools/lean_foam's to say, which plays whole battles
// with the switch off and on; held here is what that test stands on and the traps met on the way.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const source = 'unreal/TheaterCommand/Source/TheaterCommand';
const read = (file: string): string => readFileSync(`${source}/${file}`, 'utf8');
const speed = read('Campaign/TheaterSpeed.cpp');
const scene = read('Battle/SeaBattle.cpp');
const mesh = read('Battle/SeaFoamMesh.cpp');
const foam = read('Battle/SeaFoam.cpp');
/** From a text's first words to the first line after them that closes a function. */
const body = (text: string, from: string): string => {
  const a = text.indexOf(from);
  expect(a, from).toBeGreaterThan(-1);
  return text.slice(a, text.indexOf('\n}\n', a));
};

describe("a sea battle's foam written straight for the graphics chip", () => {
  it('is off unless asked for, with no row on the ship list until the Mac has timed it', () => {
    expect(speed).toMatch(/CVarLeanFoam\(\s*TEXT\("tc\.Speed\.LeanFoam"\), 0,/);
    expect(speed).toMatch(/CVarSwimmersMoved\(\s*TEXT\("tc\.Speed\.SwimmersMoved"\), 0,/);
    expect(read('Release2Ship.cpp')).not.toMatch(/tc\.Speed\.(LeanFoam|SwimmersMoved)/);
  });

  it('is asked for each picture, and keeps the old way whole behind it', () => {
    expect(body(scene, 'bool ASeaBattle::LayFoamLean(')).toMatch(/const int32 Lean = TheaterSpeed::LeanFoam\(\);\s*bFoamLean = Lean > 0 && !bMarksPool && FoamInk && Foam && Foam->Takes\(\);\s*if \(!bFoamLean\)\s*\{\s*return false;/);
    const lay = body(scene, 'void ASeaBattle::LayFoam(');
    expect(lay.indexOf('SeaFoam::Lay(FoamScene, By, FoamSheet);')).toBeGreaterThan(lay.indexOf('if (LayFoamLean(By))'));
    const marks = body(scene, 'void ASeaBattle::DrawMarks()');
    expect(marks).toMatch(/if \(bFoamLean\)\s*\{\s*SendFoam\(FV, FU, FC, FT\);\s*\}\s*else if \(FV\.Num\(\) == 0\)\s*\{\s*Foam->ClearMeshSection\(0\);\s*\}\s*else\s*\{\s*Foam->CreateMeshSection\(0, FV, FT, FN, FU, FC,/);
  });

  it('lets no job on another core touch the scene: a piece writes its own sheet, a job its own stretch of the frame', () => {
    const lay = body(scene, 'bool ASeaBattle::LayFoamLean(');
    expect(lay).toContain('ParallelFor(Count, [&Job](int32 K) { Job(K); }, EParallelForFlags::Unbalanced);');
    const pieces = foam.slice(foam.indexOf('void Pieces::Lay('));
    expect(pieces).toContain('Sheet& Mine = Laid[Piece];');
    expect(pieces.indexOf('Laid.resize(')).toBeLessThan(pieces.indexOf('Run(Used,'));
    const send = body(scene, 'void ASeaBattle::SendFoam(');
    const job = send.slice(send.indexOf('FoamHands(Pieces,'), send.indexOf('for (int32 K = 0; K < V.Num(); ++K)'));
    expect(job).toContain('Rounds[Piece]');
    expect(job).not.toMatch(/Effects|Stage|State|Foam->/);
  });

  it("keeps to the speed thread's wish for tc.Speed.SeaAside: while the kit's worker asks the scene, the foam calls no kit and moves no ship", () => {
    for (const from of ['bool ASeaBattle::LayFoamLean(', 'void ASeaBattle::SendFoam(']) {
      const text = body(scene, from).replace(/\/\/.*$/gm, '');
      expect(text, from).not.toMatch(/\bEffects\b|\bStage\b|Set(Actor|Relative|World)(Location|Rotation|Transform)/);
    }
  });

  it('never writes a frame, or a list of triangles, that somebody still reads', () => {
    expect(body(mesh, 'FSeaFoamFrameRef USeaFoamMesh::Spare()')).toMatch(/if \(Frame\.IsUnique\(\)\)[\s\S]*atomic_thread_fence\(std::memory_order_acquire\);\s*return Frame;/);
    const send = body(scene, 'void ASeaBattle::SendFoam(');
    expect(send).toMatch(/if \(!FoamCorners\.IsValid\(\) \|\| Nets != FoamNets \|\| T != FoamRest\)/);
    expect(send.indexOf('FoamCorners = MakeShared<')).toBeLessThan(send.indexOf('FoamCorners->SetNumUninitialized('));
  });

  it('draws no further than the frame holds foam, for the rest of a freshly written buffer is not cleared', () => {
    const drawn = body(mesh, 'virtual void GetDynamicMeshElements').replace(/\s+/g, ' ');
    expect(drawn).toMatch(/if \(Corners <= 0\) \{ return; \}/);
    expect(drawn).toContain('Element.NumPrimitives = static_cast<uint32>(Corners / 3);');
    expect(drawn).toContain('Element.MaxVertexIndex = static_cast<uint32>(Points - 1);');
  });

  it('is held by its own type, so the procedural mesh\'s calls come through the lean mesh\'s first', () => {
    expect(read('Battle/SeaBattle.h')).toContain('TObjectPtr<USeaFoamMesh> Foam;');
    expect(scene).toContain('Foam = NewObject<USeaFoamMesh>(this, TEXT("SeaFoam"));');
    for (const call of ['CreateMeshSection', 'ClearMeshSection']) {
      expect(body(mesh, `void USeaFoamMesh::${call}(`)).toMatch(new RegExp(`\\{\\s*Plain\\(\\);\\s*Super::${call}\\(`));
    }
    // (UpdateMeshSection and SetMeshSectionVisible cast the proxy to the engine's own: only the kept meshes' way calls one on it, and
    // the lean way is off there)
    expect(scene).not.toMatch(/Foam->(UpdateMeshSection|SetMeshSectionVisible)/);
  });
});

describe('the men in the water', () => {
  it('have the box they are left out of the picture by worked out anew, as making them again did', () => {
    const wrecks = body(scene, 'void ASeaBattle::DrawWrecks()').replace(/\s+/g, ' ');
    expect(wrecks).toMatch(/if \(bSwimmersMoved\) \{ (?:\/\/.*?\) )?static_cast<USceneComponent\*>\(SailorCopies\[Copy\]\.Get\(\)\)->UpdateBounds\(\); SailorCopies\[Copy\]->MarkRenderInstancesDirty\(\); \} else \{ SailorCopies\[Copy\]->MarkRenderStateDirty\(\); \}/);
  });
});
