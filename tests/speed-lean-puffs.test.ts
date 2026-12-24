// tc.Speed.LeanPuffs (the 3D game's battles on land, at sea and in the air): the points of all smoke, fire, dust and
// tracers written once, by the worker that draws them, just as the graphics chip holds them, and no longer sent through
// Unreal's procedural mesh, which copies some 150 bytes a point four times over for 16 new ones. The switch ships OFF
// until the Mac has timed it; held here: off by default, the old way whole behind it, the same points and colours, and
// the three traps met on the way (a proxy cast to the wrong kind, a frame written while it is read, bounds that differ).
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const source = 'unreal/TheaterCommand/Source/TheaterCommand';
const read = (file: string): string => readFileSync(`${source}/${file}`, 'utf8');
const speed = read('Campaign/TheaterSpeed.cpp');
const kit = read('Effects/BattleEffects.cpp');
const mesh = read('Effects/TheaterPuffMesh.cpp');
/** From a text's first words to the first line after them that closes a function. */
const body = (text: string, from: string): string => {
  const a = text.indexOf(from);
  expect(a, from).toBeGreaterThan(-1);
  return text.slice(a, text.indexOf('\n}\n', a));
};

describe('a battle\'s smoke and fire written straight for the graphics chip', () => {
  it('is off unless asked for, with no row on the ship list until the Mac has timed it', () => {
    expect(speed).toMatch(/CVarLeanPuffs\(\s*TEXT\("tc\.Speed\.LeanPuffs"\), 0,/);
    expect(read('Release2Ship.cpp')).not.toContain('tc.Speed.LeanPuffs');
  });

  it('keeps the old way whole: with the switch off no frame is made, and the sections are filled as before', () => {
    expect(body(kit, 'FBattleEffects::LeanFrame() const')).toMatch(/TheaterSpeed::LeanPuffs\(\) && Mesh\.IsValid\(\) \? Mesh->Spare\(\) : FPuffFrameRef\(\)/);
    const lay = body(kit, 'void FBattleEffects::Lay(');
    const lean = lay.indexOf('LayLean(FirstAt, Drawn, Frame);');
    const plain = lay.indexOf('Mesh->Plain();');
    expect(lean).toBeGreaterThan(lay.indexOf('if (Frame.IsValid())'));
    expect(plain).toBeGreaterThan(lean);
    expect(lay.indexOf('UpdateMeshSection', plain)).toBeGreaterThan(plain);
    expect(lay.slice(0, plain)).not.toContain('UpdateMeshSection');
    // (both ways end alike: the room log and the lamps)
    expect(lay.match(/LayRest\(Now, Drawn, Day\);/g)).toHaveLength(2);
  });

  it('writes the frame on the thread that drew the kit, right after its Draw, before anyone else may touch it', () => {
    for (const from of ['FBattleJolt FBattleEffects::Tick(', 'FBattleJolt FBattleEffects::TickBegin(']) {
      const tick = body(kit, from);
      expect(tick.indexOf('LeanFrame()')).toBeLessThan(tick.indexOf('Core.Draw(Now, Sight)'));
      expect(tick.indexOf('Core.Draw(Now, Sight)')).toBeLessThan(tick.indexOf('FillFrame(*Frame, Drawn,'));
    }
  });

  it('gives each point the place and the colour the sections would have had, no conversion', () => {
    const fill = body(kit, 'void FBattleEffects::FillFrame(');
    expect(fill).toContain('FVector(From[Index].X, From[Index].Y, From[Index].Z) * UnitsPerMetre');
    expect(fill).toContain('FColor(Byte[0], Byte[1], Byte[2], Byte[3])');
    expect(fill).not.toMatch(/FromSRGB|ToFColor/);
  });

  it('never writes a frame that somebody still reads', () => {
    const spare = body(mesh, 'FTheaterPuffFrameRef UTheaterPuffMesh::Spare()');
    expect(spare).toMatch(/if \(Frame\.IsUnique\(\)\)[\s\S]*atomic_thread_fence\(std::memory_order_acquire\);\s*return Frame;/);
  });

  it('draws no further than the frame holds puffs, for the rest of a freshly written buffer is not cleared', () => {
    const take = body(mesh, 'virtual void GetDynamicMeshElements').replace(/\s+/g, ' ');
    expect(take).toContain('Element.NumPrimitives = static_cast<uint32>(Puffs * CornersAPuff / 3);');
    expect(take).toContain('Element.MaxVertexIndex = static_cast<uint32>(Puffs * PointsAPuff - 1);');
    expect(take).toMatch(/if \(Puffs <= 0\) \{ return; \}/);
  });

  it('never lets the procedural mesh reach into the lean proxy as if it were its own', () => {
    const show = body(mesh, 'void UTheaterPuffMesh::SetMeshSectionVisible(');
    expect(show).toMatch(/if \(!bLeanProxy\)\s*\{\s*Super::SetMeshSectionVisible\(Section, bShow\);/);
    expect(read('Effects/TheaterPuffMesh.h')).toContain('void SetMeshSectionVisible(int32 Section, bool bShow);');
    // (the kit holds the mesh by its own type, so the one above is the one it calls; and no other call of the engine's
    // that casts the proxy is made while the frames come)
    expect(read('Effects/BattleEffects.h')).toContain('TWeakObjectPtr<UTheaterPuffMesh> Mesh;');
    for (const from of ['void FBattleEffects::LayLean(', 'void FBattleEffects::LayRest(']) {
      expect(body(kit, from)).not.toMatch(/MeshSection/);
    }
  });

  it('keeps the mesh\'s bounds as the sections made them, where the empty ones were folded included', () => {
    const lean = body(kit, 'void FBattleEffects::LayLean(');
    expect(lean).toMatch(/FBox Round = Frame->Round;\s*for \(int32 Section = Used; Section < Sections; \+\+Section\)\s*\{\s*Round \+= LeanFolds\[Section\];/);
    expect(lean).toContain('FMath::Square(500.0 * UnitsPerMetre)');
    expect(body(kit, 'void FBattleEffects::Lay(')).toContain('FMath::Square(500.0 * UnitsPerMetre)');
  });
});
