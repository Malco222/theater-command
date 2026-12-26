// tc.Speed.BladesNear (the 3D game's land battles; waste, 25 December 2026). In rice country, with the thick grass, a
// patch of rice is sixteen cards with the rice's picture and 32 solid blades that arch out of them: 320 triangles of
// blades to 64 of cards, laid as far as the cards. A blade is 13 mm across at its foot. With the switch on, a patch keeps
// its blades only in the carpet's squares within 25 m of the eye; past them it is its cards and one blade
// (Battle/LandBladesNear.h). What is drawn is meant to look the same; the proof of the mechanics is
// Tools/land_blades_near/run.sh (the game's own LandField, LandGrass, LandCarpet and LandBladesNear: which kinds are
// taken in eleven lands, the lean form to the bit, a carpet with the line walked beside one without it) and the pictures
// drawn both ways (Tools/land_field's LAND_FIELD_BLADES_NEAR).
//
// Here stands what that rests on in the sources: the switch is off as it comes and has no row; with it off nothing is
// made and nothing asked; with it on only a bladed kind gets a lean mesh, made by the same maker with the same paints,
// and the mesh it has today becomes its twin, as the corn's shadowed twin; the carpet's line is the corn's own; and the
// turn between 1 and 2 moves the line and marks the squares. And the corn (the same day, at the land thread's asking):
// it has its shadowed twin already, so with the switch on its unshadowed mesh is the lean one and nothing else changes.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { existsSync, readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand';
const read = (name: string): string => readFileSync(`${root}/Source/TheaterCommand/${name}`, 'utf8');
const near = read('Battle/LandBladesNear.h');
const nearSwitch = read('Battle/LandBladesNear.cpp');
const battle = read('Battle/LandBattle.cpp');
const battleHead = read('Battle/LandBattle.h');
const carpet = read('Battle/LandCarpet.h');
const between = (text: string, from: string, to: string): string => {
  const a = text.indexOf(from);
  expect(a, from).toBeGreaterThan(-1);
  const b = text.indexOf(to, a + from.length);
  expect(b, to).toBeGreaterThan(a);
  return text.slice(a, b);
};
const count = (text: string, word: string): number => text.split(word).length - 1;
/** Where each of some words first stands in a text, each of them there, and in this order. */
const inOrder = (text: string, words: string[]): boolean => {
  const at = words.map((word) => {
    const found = text.indexOf(word);
    expect(found, word).toBeGreaterThanOrEqual(0);
    return found;
  });
  return at.every((each, k) => k === 0 || at[k - 1] < each);
};
const layThings = between(battle, 'void ALandBattle::LayThings()', 'void ALandBattle::ShowField(');
const layClutter = between(battle, 'void ALandBattle::LayClutter(', 'const int32 Copies = ClutterCopies.Num();');
const lean = between(layThings, 'UStaticMesh* LeanMesh = nullptr;', '// The field\'s things by hierarchical instancing');
const twin = between(layThings, 'if (bCornTwin || LeanMesh)', 'ClutterTwin[Index] = TwinIndex;');

describe('the paddy\'s single blades only near the eye', () => {
  it('its switch is off as it comes, in a file of its own, with three values and no row on the ship list', () => {
    expect(nearSwitch).toMatch(/CVarBladesNear\(\s*TEXT\("tc\.Speed\.BladesNear"\), 0,/);
    expect(nearSwitch).toContain('return Value <= 0 ? 0 : Value >= 2 ? 2 : 1;');
    expect(read('Campaign/TheaterSpeed.cpp')).not.toContain('BladesNear');
    expect(read('Release2Ship.cpp')).not.toContain('BladesNear');
    // (what is lean and what is bladed knows no engine: the cloud test builds it with the field alone)
    expect(near).not.toMatch(/#include "(?!Battle\/LandField\.h")[^"]*"/);
    expect(near).not.toMatch(/\b(TArray|FString|UE_LOG|int32|TEXT\()/);
    // (the line is the corn's shadows' own, so no square is laid again that is not laid again today)
    expect(near).toContain('constexpr double To = 25.0;');
    expect(layThings).toContain('float CornShadowTo = 25.0f;');
    expect(existsSync(`${root}/Tools/land_blades_near/run.sh`)).toBe(true);
  });

  it('a kind is taken only where it is cards and nothing else but many thin solid blades', () => {
    const thin = between(near, 'inline bool ThinBlades(const LandField::BaseMesh& M)', 'inline bool Bladed(');
    expect(thin).toContain('if (!M.bGrass || M.Cards.Empty() || !M.Far.Empty() || !M.Mid.Empty() || M.Near.Empty())');
    expect(thin).toMatch(/for \(size_t T = 0; T < M\.Near\.Tris\(\); \+\+T\)\s*\{\s*if \(Breadth\(M\.Near, T\) > Thin\)\s*\{\s*return false;/);
    const bladed = between(near, 'inline bool Bladed(const LandField::BaseMesh& M)', 'inline size_t Run(');
    expect(bladed).toContain('return M.Near.Tris() >= Least && ThinBlades(M);');
    expect(near).toContain('constexpr size_t Least = 100;');
    expect(near).toContain('constexpr double Thin = 0.02;');
    // (the lean form changes the solid part alone, and keeps a blade of it)
    const leanOf = between(near, 'inline LandField::BaseMesh Lean(const LandField::BaseMesh& M)', '\n}');
    expect(leanOf).toMatch(/LandField::BaseMesh Out = M;\s*Out\.Near = FirstBlade\(M\.Near\);\s*return Out;/);
  });

  it('with the switch off nothing is made and nothing is asked for the whole battle', () => {
    // (asked once as the field's things are laid; everything made stands under that answer)
    expect(count(layThings, 'LandBladesNear::Asked()')).toBe(1);
    expect(inOrder(layThings, ['ClutterTwin.Reset();', 'BladesNearKinds.Reset();', 'BladesNearAsked = LandBladesNear::Asked();', 'UStaticMesh* LeanMesh = nullptr;'])).toBe(true);
    expect(lean).toMatch(/^UStaticMesh\* LeanMesh = nullptr;\s*const bool bCornLean = [^;]*;\s*int32 LeanAt = -1;/);
    // (the beet, a switch of its own, tests/waste-leaves-near.test.ts, shares the block)
    expect(lean).toContain('if (bFlatLeaves || (BladesNearAsked != 0 && bClutter && !bStalks && (bCornLean || (Base != LandField::Base::Wheat && LandBladesNear::Bladed(Shape)))))');
    expect(lean).toMatch(/const bool bFlatLeaves = LeavesNearAsked != 0 && /);
    expect(count(battle, 'LandBladesNear::Bladed(')).toBe(1);
    expect(count(battle, 'LandBladesNear::Lean(')).toBe(1);
    // (the kinds are listed only where a lean mesh was made, and everything later goes by that list)
    expect(count(battle, 'BladesNearKinds.AddUnique(Kind);')).toBe(1);
    expect(inOrder(lean, ['if (LeanMesh)', 'ThingMeshes.Add(LeanMesh);', 'BladesNearKinds.AddUnique(Kind);'])).toBe(true);
    expect(layThings).toMatch(/for \(const int32 Kind : BladesNearKinds\)\s*\{\s*Carpet->ShadowTo\[static_cast<size_t>\(Kind\)\] = BladesNearAsked == 1 \? LandBladesNear::To : 1\.0e9;\s*\}\s*if \(BladesNearAsked != 0\)\s*\{\s*UE_LOG/);
    // (a frame's part: nothing but one look at an empty list)
    expect(layClutter).toMatch(/if \(BladesNearKinds\.Num\(\) > 0 \|\| BladesCornCopies\.Num\(\) > 0\)\s*\{\s*const int32 BladesNow = LandBladesNear::Asked\(\) == 1 \? 1 : 2;/);
    expect(count(layClutter, 'LandBladesNear::Asked()')).toBe(1);
    expect(count(battle, 'LandBladesNear::Asked()')).toBe(2);
    expect(battleHead).toContain('TArray<int32> BladesNearKinds;');
    expect(battleHead).toContain('int32 BladesNearAsked = 0, BladesWholeTris = 0, BladesLeanTris = 0;');
  });

  it('the lean mesh is made by the same maker with the same paints, and the mesh of today becomes the twin', () => {
    expect(lean).toContain('const LandField::BaseMesh LeanShape = bFlatLeaves ? LandLeavesNear::Lean(Shape) : LandBladesNear::Lean(Shape);');
    expect(lean).toContain('LeanMesh = LeanShape.Near.Tris() < Shape.Near.Tris() ? LandParts::ThingMesh(this, FName(*(Name + TEXT("_LeanMesh"))), LeanShape, Tint, Paint, Leaves, U, Further, bOnBark) : nullptr;');
    // (the whole mesh is made by the line it was always made by, with the same words after its name)
    expect(layThings).toContain('UStaticMesh* Mesh = LandParts::ThingMesh(this, FName(*(Name + TEXT("_Mesh"))), Shape, Tint, Paint, bStalks ? nullptr : Leaves, U, Further, bOnBark, bQuick ? &Filled[Kind * Shades + Shade] : nullptr);');
    // (chosen before the instanced mesh is set up, which then takes it as it takes any mesh: one SetStaticMesh, the same
    // paints, and everything after it, the wind, the shadows' word, the end distance, by the same lines as today)
    expect(inOrder(layThings, ['UStaticMesh* Mesh = LandParts::ThingMesh(', 'UStaticMesh* LeanMesh = nullptr;', 'ThingMeshes.Add(LeanMesh);',
      'UStaticMesh* OwnMesh = LeanMesh && (!bCornLean || BladesNearAsked == 1) ? LeanMesh : Mesh;', 'Copies->SetStaticMesh(OwnMesh);',
      'Copies->SetMaterial(0, Paint);', 'Windblown(Copies, bSways, bClutter, bSlab);', 'Copies->RegisterComponent();'])).toBe(true);
    expect(count(layThings, 'Copies->SetStaticMesh(')).toBe(1);
    // (the twin: the whole mesh, laid as the corn's shadowed twin is, with the same sway and the same end; it casts no
    // shadow, as the rice casts none today)
    expect(inOrder(twin, ['NewObject<UInstancedStaticMeshComponent>(this, FName(*(Name + (bCornTwin ? TEXT("_Shadowed") : TEXT("_Whole")))));', 'Shadowed->SetStaticMesh(Mesh);', 'Shadowed->SetMaterial(0, Paint);',
      'Windblown(Shadowed, bSways, true, bSlab);', 'Shadowed->SetCastShadow(bCornTwin);', 'Shadowed->SetCullDistances(0, FMath::RoundToInt32(Shape.FarFrom * U));', 'Shadowed->RegisterComponent();',
      'Shadowed->SetRemoveSwap();', 'const int32 TwinIndex = ClutterCopies.Add(Shadowed);'])).toBe(true);
    // (the corn is as it was: its own mesh casts no shadow where it has a twin, and a kind is never both)
    expect(layThings).toContain('const bool bCornTwin = bClutter && Base == LandField::Base::Wheat && CornShadowTo > 0.0f;');
    expect(layThings).toContain('Copies->SetCastShadow((!bClutter || Base == LandField::Base::Wheat || bStalks) && !bCornTwin);');
  });

  it('the carpet lays a square in the twin while its nearest point is inside the kind\'s line, and gives the turn a second', () => {
    expect(carpet).toContain('std::vector<double> ShadowTo;');
    expect(carpet).toContain('std::vector<int32_t> Twin;');
    expect(carpet).toMatch(/Sq\.LaidNear < ShadowTo\[/);
    expect(carpet).toContain('void Mark(double X, double Y, double Radius)');
    // (turned between 1 and 2: the line moves, the squares held are marked, nothing else)
    expect(layClutter).toMatch(/if \(BladesNow != BladesNearAsked\)\s*\{\s*for \(const int32 Kind : BladesNearKinds\)\s*\{\s*Carpet->ShadowTo\[static_cast<size_t>\(Kind\)\] = BladesNow == 1 \? LandBladesNear::To : 1\.0e9;\s*\}\s*if \(BladesNearKinds\.Num\(\) > 0\)\s*\{\s*Carpet->Mark\(EyeAt\.X, EyeAt\.Y, 96\.0\);\s*Carpet->Mark\(LookAt\.X, LookAt\.Y, 48\.0\);\s*\}/);
    expect(layClutter).toContain('%d patches laid whole and %d lean, %d triangles for the %d they were');
  });

  it('the corn, which has its shadowed twin already, gets the lean mesh for its unshadowed one and nothing else', () => {
    // (taken by its cards and thin blades alone, and only where its shadowed twin is made: the same words as bCornTwin's)
    expect(lean).toContain('const bool bCornLean = bClutter && Base == LandField::Base::Wheat && CornShadowTo > 0.0f && LandBladesNear::ThinBlades(Shape);');
    expect(count(battle, 'LandBladesNear::ThinBlades(')).toBe(1);
    // (never a bladed kind: its line stays the corn's own, CornShadowTo, and no square of it is ever marked)
    expect(lean).toMatch(/if \(bCornLean\)\s*\{\s*CornWholeTris = [^;]*;\s*CornLeanTris = [^;]*;\s*\}\s*else\s*\{\s*BladesNearKinds\.AddUnique\(Kind\);/);
    expect(layThings).toMatch(/if \(CornShadowTo > 0\.0f\)\s*\{\s*Carpet->ShadowTo\[static_cast<size_t>\(LandField::Base::Wheat\)\] = CornShadowTo;\s*\}/);
    // (with 2 as the field is made its unshadowed mesh is the whole one, with the lean one made beside it for the turn)
    expect(lean).toContain('UStaticMesh* OwnMesh = LeanMesh && (!bCornLean || BladesNearAsked == 1) ? LeanMesh : Mesh;');
    // (which meshes to turn: listed only where a lean one was made, by the numbers the game keeps them under)
    expect(inOrder(layThings, ['BladesCornCopies.Reset();', 'const int32 MeshAt = ThingMeshes.Add(Mesh);', 'LeanAt = ThingMeshes.Add(LeanMesh);', 'const int32 Index = ClutterCopies.Add(Copies);'])).toBe(true);
    expect(layThings).toMatch(/if \(bCornLean && LeanMesh\)\s*\{\s*BladesCornCopies\.Add\(Index\);\s*BladesCornWhole\.Add\(MeshAt\);\s*BladesCornLean\.Add\(LeanAt\);\s*\}\s*if \(bCornTwin \|\| LeanMesh\)/);
    expect(count(battle, 'BladesCornCopies.Add(')).toBe(1);
    // (the shadowed twin is the whole mesh, as it was: the corn's shadows and its bundles near the eye are untouched)
    expect(twin).toContain('Shadowed->SetStaticMesh(Mesh);');
    expect(twin).toContain('Shadowed->SetCastShadow(bCornTwin);');
    // (turned between 1 and 2: the unshadowed meshes take the other mesh, taken out and put in again, their places kept;
    // no square is laid again for it)
    const turn = between(layClutter, 'for (int32 Corn = 0; Corn < BladesCornCopies.Num(); ++Corn)', 'BladesNearAsked = BladesNow;');
    expect(inOrder(turn, ['const int32 MeshAt = BladesNow == 1 ? BladesCornLean[Corn] : BladesCornWhole[Corn];', 'Unshadowed->GetStaticMesh() == Wanted)', 'Unshadowed->UnregisterComponent();',
      'Unshadowed->SetStaticMesh(Wanted);', 'Unshadowed->RegisterComponent();'])).toBe(true);
    expect(turn).not.toMatch(/AddInstance|RemoveInstance|ClearInstances|Carpet->Mark/);
    expect(count(layClutter, 'ClutterTwin[Own]')).toBeGreaterThanOrEqual(2);
    expect(battleHead).toContain('TArray<int32> BladesCornCopies, BladesCornWhole, BladesCornLean;');
    expect(battleHead).toContain('int32 CornWholeTris = 0, CornLeanTris = 0;');
  });
});
