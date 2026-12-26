// tc.Speed.WarmTwins (the 3D game's land battles): with tc.Speed.WarmField's shelf hung, the film's first close shot of
// men still stood 115 ms and its first close shot of a vehicle 153 ms (the Mac, 24 December 2026), each with one paint
// drawn for the first time. Those paints are worn by instanced meshes of kinds no instance of which is in the opening's
// picture: a dressed man's nearer levels are meshes of their own on M_LandCloth and stay empty until a man stands 50
// lines tall, and what the field lays only near the eye is laid when the eye comes near. In a game run from the editor's
// binary a paint's shaders come the first time a mesh in it is drawn, so Unreal's asking ahead as such a mesh is
// registered does not spare them. With the switch on the shelf also holds one twin of every kind of instanced mesh the
// battle has made, drawn yet or not: two copies a thousandth of their size at the sheets' two places.
// Held here: the variable comes 0, is on no row, and is read once with the shelf's first frame; with it off nothing of
// it is made, looked through or said; a twin is made as the battle's own makers make an instanced mesh, with all they
// set that bears on how it is drawn; kinds are told apart by the paints of the nearest level, the ways and the mesh's
// layout; the twins that keep a place a frame before are the kinds the three makers make so, moved as those move theirs
// and told once that they stand; the looks go on while the shelf hangs and what is hung late is stepped; it all comes
// down with the shelf; the night's reader reads the game's own line; and the Mac's list flies it beside the shelf alone.
// @ts-ignore (node's own modules: the test reads the 3D game's sources from the tree and runs the reader)
import { spawnSync } from 'node:child_process';
// @ts-ignore
import { mkdtempSync, readdirSync, readFileSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand';
const source = `${root}/Source/TheaterCommand`;
const speed = readFileSync(`${source}/Campaign/TheaterSpeed.cpp`, 'utf8');
const head = readFileSync(`${source}/Campaign/TheaterSpeed.h`, 'utf8');
const ship = readFileSync(`${source}/Release2Ship.cpp`, 'utf8');
const battle = readFileSync(`${source}/Battle/LandBattle.cpp`, 'utf8');
const battleHead = readFileSync(`${source}/Battle/LandBattle.h`, 'utf8');
const warm = readFileSync(`${source}/Battle/LandBattleWarm.cpp`, 'utf8');
const tool = `${root}/Tools/speed_night/pipes.py`;
const reader = readFileSync(tool, 'utf8');
const night = readFileSync(`${root}/Tools/speed_night/night-speed.sh`, 'utf8');
const between = (text: string, from: string, to: string): string => {
  const a = text.indexOf(from);
  expect(a, from).toBeGreaterThan(-1);
  const b = text.indexOf(to, a + from.length);
  expect(b, to).toBeGreaterThan(a);
  return text.slice(a, b);
};
const begin = between(warm, 'void ALandBattle::BeginWarmField()', 'bool ALandBattle::WarmSheet(');
const twin = between(warm, 'bool ALandBattle::WarmTwin(', 'void ALandBattle::WarmLook()');
const look = between(warm, 'void ALandBattle::WarmLook()', 'void ALandBattle::WarmField(');
const field = between(warm, 'void ALandBattle::WarmField(', 'void ALandBattle::WarmFieldDone(');
const done = warm.slice(warm.indexOf('void ALandBattle::WarmFieldDone('));
const number = (name: string): number => {
  const found = warm.match(new RegExp(`constexpr (?:double|int32) ${name} = ([\\d.e-]+);`));
  expect(found, name).not.toBeNull();
  return Number(found![1]);
};
// (what a maker calls on the mesh it makes, and the members it sets, in the order written)
const setOn = (text: string, who: string): string[] => [...text.matchAll(new RegExp(`\\b${who}->(\\w+)(?:\\(| = )`, 'g'))].map((m) => m[1]);

describe('a twin of every kind of instanced mesh a land battle has made, hung with the opening\'s shelf', () => {
  it('comes 0 as a variable, is on no row, and is read once with the shelf\'s first frame', () => {
    expect(speed).toMatch(/CVarWarmTwins\(\s*TEXT\("tc\.Speed\.WarmTwins"\), 0,/);
    expect(speed).toMatch(/bool WarmTwins\(\)\s*\{\s*return CVarWarmTwins\.GetValueOnGameThread\(\) != 0;\s*\}/);
    expect(head).toContain('tc.Speed.WarmTwins    (with tc.Speed.WarmField) 0 (default)');
    expect(between(head, 'tc.Speed.WarmTwins    (with', 'tc.Speed.WarmTell ')).toContain('Not timed on the Mac: off until it is.');
    expect(head).toMatch(/bool WarmTwins\(\); \/\/ \(tc\.Speed\.WarmTwins, with tc\.Speed\.WarmField\)/);
    // (no row of the ship list names it: the Mac times it first)
    expect(ship).not.toContain('WarmTwins');
    // (read after the shelf's own way out, so a battle without the shelf never asks; and nowhere else)
    expect(warm.match(/TheaterSpeed::WarmTwins\(\)/g)).toHaveLength(1);
    const read = field.indexOf('bWarmTwins = TheaterSpeed::WarmTwins();');
    expect(read).toBeGreaterThan(field.indexOf('if (!TheaterSpeed::WarmField() || !Eye || !Root)'));
    expect(read).toBeLessThan(field.indexOf('++WarmFrames;'));
    expect(begin).toContain('bWarmTwins = bWarmTwinsMoving = false;');
  });

  it('makes, looks through and says nothing with the switch off', () => {
    // (the one call of the maker stands under the switch as the shelf read it)
    expect(look).toMatch(/if \(bWarmTwins\)\s*\{\s*TArray<UInstancedStaticMeshComponent\*> Kinds;\s*GetComponents\(Kinds\);\s*for \(const UInstancedStaticMeshComponent\* Kind : Kinds\)\s*\{\s*WarmTwin\(Kind\);\s*\}\s*\}/);
    expect(warm.match(/\bWarmTwin\(/g)).toHaveLength(2);
    // (no look beyond the shelf's three, no longer stepping, no second line)
    expect(field).toContain('bool bLook = bWarmTwins && WarmFrames > LandWarm::Moves && WarmFrames % LandWarm::TwinLooks == 0;');
    expect(field).toMatch(/if \(bHungNew && WarmFrames > LandWarm::Looks\[2\]\)\s*\{[^}]*WarmStepTo = WarmFrames \+ LandWarm::Moves;\s*\}/);
    expect(done).toMatch(/if \(bWarmTwins\)\s*\{\s*UE_LOG\(LogTheater, Display, TEXT\("Land battle: the opening's shelf held %d twins/);
    // (and with none hung nothing is told to stand: the flag is set only where a twin that keeps a place was moved)
    expect(field.match(/bWarmTwinsMoving = [^;]+;/g)).toEqual(['bWarmTwinsMoving = bMoved && bKeeping;']);
    const kept = between(field, 'if (Shelf == &WarmTwins && WarmTwinKeeps.IsValidIndex(Nth) && WarmTwinKeeps[Nth])', 'int32 K = 0;');
    expect(kept).toMatch(/Copies->MarkRenderInstancesDirty\(\);\s*bKeeping = true;\s*continue;\s*\}\s*$/);
    expect(field.match(/bKeeping = true;/g)).toHaveLength(1);
    // (the shelf's own line keeps its words, which the reader of earlier nights knows)
    expect(done).toContain('TEXT("Land battle: the opening hung %d sheets and %d fallen copies round the eye for %.2f s (%d frames, the slowest %.0f ms; %s), so that the fight finds their paints ready: %s. (tc.Speed.WarmField 0: none, as before)")');
  });

  it('makes a twin as the battle\'s own makers make an instanced mesh, with all they set that bears on how it is drawn', () => {
    const made = setOn(twin.slice(twin.indexOf('NewObject<UInstancedStaticMeshComponent>')), 'Own');
    expect(made).toEqual(['SetupAttachment', 'SetStaticMesh', 'SetMaterial', 'SetCollisionEnabled', 'SetCanEverAffectNavigation', 'SetEvaluateWorldPositionOffset',
      'WorldPositionOffsetDisableDistance', 'SetCastShadow', 'bCastShadowAsTwoSided', 'bReceivesDecals', 'SetRenderCustomDepth', 'SetCullDistances', 'SetNumCustomDataFloats',
      'SetMobility', 'SetHasPerInstancePrevTransforms', 'SetHiddenInGame', 'bCastHiddenShadow', 'RegisterComponent', 'AddInstance']);
    // (the men's two makers, the far vehicles' and the field's own: nothing they set is left out but what is no way of
    // drawing: an instance's own numbers, how a place is given back, an empty part's hiding, the shadow cache's hint)
    const apart = ['SetCustomData', 'SetCustomDataValue', 'SetRemoveSwap', 'SetVisibility', 'ShadowCacheInvalidationBehavior', 'SetTranslucentSortPriority'];
    const things = between(battle, 'const auto Windblown = [this, SwayTo, U]', 'bool ALandBattle::TellWindMotion(').slice(0, 30000);
    for (const [file, who] of [['LandVat', 'Copies'], ['LandCloth', 'Copies'], ['LandCrowd', 'Copies'], ['LandCrowd', 'Thrower']] as const) {
      const theirs = setOn(readFileSync(`${source}/Battle/${file}.cpp`, 'utf8'), who).filter((name: string) => /^(Set|b[A-Z]|[A-Z]\w+$)/.test(name) && (name.startsWith('Set') || name.startsWith('b')));
      expect(theirs.length, file).toBeGreaterThan(5);
      for (const name of theirs) {
        expect(made.includes(name) || apart.includes(name), `${file}: ${who}->${name}`).toBe(true);
      }
    }
    const fields = setOn(things, 'Copies').filter((n: string) => n.startsWith('Set') || n === 'WorldPositionOffsetDisableDistance' || n.startsWith('b'));
    expect(fields.length).toBeGreaterThan(5);
    for (const name of fields) {
      expect(made.includes(name) || apart.includes(name), `LandBattle: Copies->${name}`).toBe(true);
    }
    // (each copied from the kind's own, which is only read: a pointer it cannot be changed by)
    expect(twin.startsWith('bool ALandBattle::WarmTwin(const UInstancedStaticMeshComponent* Like)')).toBe(true);
    expect(battleHead).toContain('bool WarmTwin(const UInstancedStaticMeshComponent* Like);');
    for (const copied of ['Own->SetMaterial(K, Like->GetMaterial(K));', 'Own->SetEvaluateWorldPositionOffset(Like->bEvaluateWorldPositionOffset);',
      'Own->WorldPositionOffsetDisableDistance = Like->WorldPositionOffsetDisableDistance;', 'Own->SetCastShadow(Like->CastShadow);',
      'Own->bCastShadowAsTwoSided = Like->bCastShadowAsTwoSided;', 'Own->bReceivesDecals = Like->bReceivesDecals;', 'Own->SetRenderCustomDepth(Like->bRenderCustomDepth);',
      'Own->SetCullDistances(Like->InstanceStartCullDistance, Like->InstanceEndCullDistance);', 'Own->SetNumCustomDataFloats(Like->NumCustomDataFloats);']) {
      expect(twin, copied).toContain(copied);
    }
    // (whether the wind's bending counts as movement, tc.Speed.StillLeaves: reached by its name as TellWindMotion reaches
    // it, so that an engine without it still builds, and laid before the twin enters the field)
    const byName = 'FindFProperty<FBoolProperty>(UStaticMeshComponent::StaticClass(), FName(TEXT("bWorldPositionOffsetWritesVelocity")))';
    expect(twin).toContain(byName);
    expect(battle).toContain(byName);
    expect(twin).toContain('const bool bWindMoves = Writes ? Writes->GetPropertyValue_InContainer(Like) : true;');
    // (laid only where the kind was told so: the men and the vehicles, which are never told, have twins never told;
    // by the property itself and not by TellWindMotion, whose callers tests/speed-still-leaves.test.ts counts)
    expect(twin).toMatch(/if \(Writes && !bWindMoves\)\s*\{\s*Writes->SetPropertyValue_InContainer\(Own, false\);\s*\}/);
    expect(warm).not.toMatch(/\bTellWindMotion\(/);
    expect(twin.indexOf('Writes->SetPropertyValue_InContainer(Own, false);')).toBeGreaterThan(twin.indexOf('NewObject<'));
    expect(twin.indexOf('Writes->SetPropertyValue_InContainer(Own, false);')).toBeLessThan(twin.indexOf('Own->RegisterComponent();'));
    expect(warm).toContain('#include "UObject/UnrealType.h"');
    // (a part kept out of the picture for its shadow alone, as LandCrowd's throwers are)
    expect(twin).toContain('const bool bShadeOnly = Like->bHiddenInGame && Like->bCastHiddenShadow;');
    expect(twin).toMatch(/if \(bShadeOnly\)\s*\{\s*Own->SetHiddenInGame\(true\);\s*Own->bCastHiddenShadow = true;\s*\}/);
    const thrower = readFileSync(`${source}/Battle/LandCrowd.cpp`, 'utf8');
    expect(thrower).toMatch(/Thrower->SetHiddenInGame\(true\);\s*Thrower->bCastHiddenShadow = true;/);
    // (two copies a thousandth of their size at the sheets' two places, and never more twins than the cap)
    expect(twin).toContain('Own->AddInstance(FTransform(Frame.GetRotation(), Frame.TransformPosition(Where * UnitsPerMetre), FVector(LandWarm::CopySize)), true);');
    expect(number('CopySize')).toBeLessThanOrEqual(0.001);
    expect(number('TwinsMost')).toBeLessThanOrEqual(64);
    expect(twin).toContain('WarmTwins.Num() >= LandWarm::TwinsMost');
  });

  it('tells kinds apart by the paints of the nearest level, the ways and the layout of the mesh\'s points', () => {
    // (the nearest level: what a mesh whose bounds hold the eye is drawn at, and the one a field of far things lacks)
    expect(twin).toContain('FStaticMeshLODResources& Nearest = Drawn->LODResources[0];');
    // (read only: nothing of the mesh is written through it)
    expect(twin).not.toMatch(/\b(?:Nearest|Drawn|Shape)(?:\.|->)\w+(?:\[[^\]]*\])?\s*(?:=[^=]|\+=|-=|\|=)/);
    expect(twin).not.toMatch(/\b(?:Nearest|Drawn|Shape)(?:\.|->)(?:Set|Add|Remove|Reset|Empty|Init|Release|Build|Modify|Mark)\w*\(/);
    expect(twin).toMatch(/for \(const FStaticMeshSection& Section : Nearest\.Sections\)\s*\{\s*bThrows \|= Section\.bCastShadow;\s*const UMaterialInterface\* Paint = LandWarm::PaintOf\(Like->GetMaterial\(Section\.MaterialIndex\)\);/);
    expect(twin).toContain('if (Paint && !Kind.Paints.Contains(Paint))');
    // (a mesh with nothing to draw, a kind hung already, the shelf's own parts: none)
    expect(twin).toMatch(/if \(!Drawn \|\| Drawn->LODResources\.Num\(\) == 0\)\s*\{\s*return false;\s*\}/);
    expect(twin).toMatch(/if \(Kind\.Paints\.Num\(\) == 0\)\s*\{\s*return false;\s*\}/);
    expect(twin).toMatch(/for \(const TArray<TObjectPtr<UInstancedStaticMeshComponent>>\* Shelf : \{ &WarmCopies, &WarmTwins \}\)\s*\{\s*for \(const TObjectPtr<UInstancedStaticMeshComponent>& Own : \*Shelf\)\s*\{\s*if \(Own\.Get\(\) == Like\)\s*\{\s*return false;/);
    expect(twin).toMatch(/if \(Had\.Ways == Kind\.Ways && Had\.Paints == Kind\.Paints\)\s*\{\s*return false;\s*\}/);
    expect(twin.indexOf('WarmKinds.Add(Kind);')).toBeLessThan(twin.indexOf('NewObject<'));
    // (every way has a bit of its own)
    const ways = between(twin, 'uint32 Layout = ', 'for (const FWarmKind& Had : WarmKinds)');
    const bits = [...ways.matchAll(/\? (\d+)u : 0u/g)].map((m) => Number(m[1]));
    expect(bits).toEqual([16, 32, 64, 256, 512, 1024, 2048, 4096, 8192, 16384, 32768, 65536]);
    expect(ways).toContain('GetNumTexCoords()) & 15u');
    for (const way of ['bShade ? 256u', 'bShadeOnly ? 512u', 'Like->bRenderCustomDepth ? 1024u', 'bMoves ? 2048u', 'bKeeps ? 4096u', 'Like->bEvaluateWorldPositionOffset ? 8192u',
      'Like->bReceivesDecals ? 16384u', 'Like->bCastShadowAsTwoSided ? 32768u', 'bWindMoves ? 65536u']) {
      expect(ways, way).toContain(way);
    }
    expect(twin).toContain('const bool bShade = Like->CastShadow && bThrows;');
    // (the addresses are kept to tell paints apart by and never read through)
    expect(battleHead).toMatch(/struct FWarmKind\s*\{\s*TArray<const void\*, TInlineAllocator<4>> Paints;\s*uint32 Ways = 0;\s*\};/);
    expect(warm).toContain('#include "StaticMeshResources.h"');
  });

  it('keeps a place a frame before for the kinds the three makers make so, and moves those twins as the makers move theirs', () => {
    // (what LandVat, LandCloth and LandCrowd make they hand to the battle's three lists, and nobody else on land keeps
    // such a place: a fourth maker that does must be added to WarmTwin's)
    expect(twin).toContain('const bool bKeeps = bMoves && !bShadeOnly && (Holds(ClothKept) || Holds(VatKept) || Holds(CrowdKept));');
    expect(twin).toContain('return Kept.ContainsByPredicate([Like](const TObjectPtr<UObject>& Held) { return Held.Get() == Like; });');
    expect(battle).toMatch(/Vat = MakeShared<FLandVat>\(this, [^\n]+, VatKept\);/);
    expect(battle).toMatch(/Cloth = MakeShared<FLandCloth>\(this, [^\n]+, ClothKept\);/);
    expect(battle).toMatch(/FarCrowd = MakeShared<FLandCrowd>\(this, [^\n]+, CrowdKept\);/);
    const keepers = (readdirSync(`${source}/Battle`) as string[]).filter((name: string) => name.startsWith('Land') && name.endsWith('.cpp')
      && readFileSync(`${source}/Battle/${name}`, 'utf8').includes('SetHasPerInstancePrevTransforms(true)')).sort();
    expect(keepers).toEqual(['LandBattleWarm.cpp', 'LandCloth.cpp', 'LandCrowd.cpp', 'LandVat.cpp']);
    for (const file of ['LandVat', 'LandCloth', 'LandCrowd']) {
      const maker = readFileSync(`${source}/Battle/${file}.cpp`, 'utf8');
      const at = maker.indexOf('Copies->SetHasPerInstancePrevTransforms(true);');
      expect(maker.slice(at, at + 900), file).toMatch(/Keep->Add\(Copies\);/);
      // (set on a moving part, before it is registered)
      expect(maker.slice(at - 200, at), file).toContain('Copies->SetMobility(EComponentMobility::Movable);');
    }
    expect(twin).toMatch(/if \(bMoves\)\s*\{\s*Own->SetMobility\(EComponentMobility::Movable\);\s*\}\s*if \(bKeeps\)\s*\{[^}]*Own->SetHasPerInstancePrevTransforms\(true\);\s*\}/);
    expect(twin.indexOf('Own->SetHasPerInstancePrevTransforms(true);')).toBeLessThan(twin.indexOf('Own->RegisterComponent();'));
    expect(twin).toContain('WarmTwinKeeps.Add(bKeeps);');
    // (moved by the engine's batch update, the one that takes the place a frame before, both in the part's own frame:
    // LandCrowd's SetPlace)
    expect(field).toContain('Copies->BatchUpdateInstancesTransforms(0, Now, Before, false, false, false);');
    expect(readFileSync(`${source}/Battle/LandCrowd.cpp`, 'utf8')).toContain('Copies->BatchUpdateInstancesTransforms(Slot, OneAt, OneBefore, false, false, false);');
    expect(field).toContain('Now.Add(FTransform(Frame.GetRotation(), Frame.TransformPosition(Where * UnitsPerMetre), FVector(LandWarm::CopySize)).GetRelativeTransform(Home));');
    expect(field).toContain('Before.Add(FTransform(Was.GetRotation(), Was.TransformPosition(Where * UnitsPerMetre), FVector(LandWarm::CopySize)).GetRelativeTransform(Home));');
    // (where the shelf hung a frame before; and the frame after its last move they are told once that they stand)
    expect(field).toContain('const FTransform Was = bMoved && WarmFrames > 1 ? FTransform(WarmTurned, WarmAt) : Frame;');
    expect(field.indexOf('const FTransform Was = ')).toBeLessThan(field.indexOf('WarmAt = At;'));
    expect(field).toContain('if (bMoved || bWarmTwinsMoving)');
  });

  it('looks again while the shelf hangs, steps what is hung late, and takes it all down with the shelf', () => {
    // (a live battle's men, and their kinds with them, come with its first piece: looked through every few frames)
    expect(number('TwinLooks')).toBeGreaterThanOrEqual(4);
    expect(number('TwinLooks')).toBeLessThanOrEqual(30);
    // (the late hang counts the twins too, and the shelf may not come down until its stepping is over)
    expect(field).toContain('const int32 Had = WarmSheets.Num() + WarmCopies.Num() + WarmTwins.Num();');
    expect(field).toContain('bHungNew = WarmSheets.Num() + WarmCopies.Num() + WarmTwins.Num() > Had;');
    expect(field).toContain('const bool bStep = WarmFrames <= WarmStepTo;');
    expect(field).toContain('else if (WarmFrames > WarmStepTo + 2 && WarmQuick >= LandWarm::QuickWanted && Hung >= LandWarm::Least)');
    // (and at its longest whatever is hung: the eight seconds are the shelf's)
    expect(field).toContain('if (Hung >= LandWarm::Most)');
    for (const part of [done, begin]) {
      expect(part).toMatch(/for \(const TObjectPtr<UInstancedStaticMeshComponent>& Old : WarmTwins\)\s*\{\s*if \(Old\)\s*\{\s*Old->DestroyComponent\(\);\s*\}\s*\}\s*WarmTwins\.Reset\(\);\s*WarmTwinKeeps\.Reset\(\);\s*WarmKinds\.Reset\(\);/);
    }
    // (the list is the collector's to see while they hang)
    expect(battleHead).toMatch(/UPROPERTY\(\)\s*TArray<TObjectPtr<UInstancedStaticMeshComponent>> WarmTwins;/);
  });
});

// (the game's own words for its second line, filled as its UE_LOG would fill them)
const written = (count: number, names: string): string => {
  const at = warm.indexOf('TEXT("Land battle: the opening\'s shelf held');
  expect(at).toBeGreaterThan(0);
  const format = warm.slice(at + 6, warm.indexOf('")', at));
  expect(format.match(/%[ds]/g)).toEqual(['%d', '%s']);
  return format.replace('%d', String(count)).replace('%s', names);
};
const kinds = 'M_LandClothFar (no shadow) (moving) (no wind), M_LandCloth (moving) (no wind), M_LandThing + M_LandLeaves, M_LandCrowd (its shadow alone) (no wind)';
const twinsLine = written(4, kinds);
const python = spawnSync('python3', ['--version']).status === 0;

describe('the night\'s reader and the Mac\'s list know the twins', () => {
  it('reads the game\'s own line of them', () => {
    expect(twinsLine).toBe(`Land battle: the opening's shelf held 4 twins of the battle's instanced kinds beside them, drawn yet or not: ${kinds}. (tc.Speed.WarmTwins 0: none, as before)`);
    const found = reader.match(/^TWINS = re\.compile\(r"(.+)"\)$/m);
    expect(found).not.toBeNull();
    expect(twinsLine.match(new RegExp(found![1]))?.slice(1)).toEqual(['4', kinds]);
    // (a shelf with no instanced mesh to twin says so, and the reader takes that too)
    expect(done).toContain('WarmTwinNames.IsEmpty() ? TEXT("none") : *WarmTwinNames');
    expect(written(0, 'none').match(new RegExp(found![1]))?.slice(1)).toEqual(['0', 'none']);
    // (the shelf's own line is none of theirs)
    expect(new RegExp(found![1]).test('Land battle: the opening hung 7 sheets and 3 fallen copies round the eye for 1.42 s (61 frames, the slowest 484 ms; the frames quick again), so that the fight finds their paints ready: M_LandArmour. (tc.Speed.WarmField 0: none, as before)')).toBe(false);
    // (the names a twin is said by: its paints, then its ways in the words the shelf's line uses)
    expect(twin).toContain('bShadeOnly ? TEXT(" (its shadow alone)") : bShade ? TEXT("") : TEXT(" (no shadow)")');
    expect(twin).toContain('bKeeps ? TEXT(" (moving)") : TEXT("")');
  });

  it.runIf(python)('prints them under the shelf\'s line, and says so where a shelf hung without them', () => {
    const columns = ['FrameTime', 'PSO/PSOMisses', 'PSO/PSOComputeMisses', 'PSO/GraphicsPSOHitch', 'PSO/GraphicsPSOHitchTime', 'Shaders/NumShadersCreated', 'Shaders/NumShaderMapsUsedForRendering'];
    const rows: string[] = [];
    for (let row = 0; row < 400; ++row) {
      const late = row === 102 || row === 103;
      rows.push([late ? 120 : 16.7, late ? 3 : 0, 0, late ? 1 : 0, late ? 103.3 : 0, 50 + (row >= 102 ? 4 : 0), 20 + (row >= 102 ? 2 : 0)].join(','));
    }
    const tag = (frame: number, text: string): string => `[2026.12.26-01.40.${String(10 + Math.floor(frame / 60)).padStart(2, '0')}:000][${String(frame % 1000).padStart(3, ' ')}]${text}`;
    const shelf = 'Land battle: the opening hung 7 sheets and 3 fallen copies round the eye for 1.42 s (61 frames, the slowest 484 ms; the frames quick again), so that the fight finds their paints ready: M_LandArmour, M_LandMen. (tc.Speed.WarmField 0: none, as before)';
    const read = (withTwins: boolean): string => {
      const folder = mkdtempSync(join(tmpdir(), 'twins-'));
      const csv = join(folder, 'run.csv');
      const log = join(folder, 'run.log');
      writeFileSync(csv, [...rows, columns.join(',')].join('\n') + '\n');
      writeFileSync(log, [
        tag(0, 'LogCsvProfiler: Display: CSVEvent "GC" [Frame 0]'),
        tag(100, 'LogTheater: Display: Land battle: field opened: the ground built in 0.60 s and laid in 2.03 s, the men in 0.29 s (0), the tanks in 0.54 s (0)'),
        tag(160, `LogTheater: Display: ${shelf}`),
        ...(withTwins ? [tag(160, `LogTheater: Display: ${twinsLine}`)] : []),
      ].join('\n') + '\n');
      const out = spawnSync('python3', ['-I', tool, csv, log], { encoding: 'utf8' });
      expect(out.status, out.stderr).toBe(0);
      return out.stdout as string;
    };
    const withThem = read(true);
    expect(withThem).toContain('The opening\'s shelf (tc.Speed.WarmField): 7 sheets and 3 fallen copies hung 1.42 s');
    expect(withThem).toContain(`And twins of the battle's instanced kinds on it (tc.Speed.WarmTwins): 4: ${kinds}`);
    // (the twins' pipelines, made while the shelf hung, are the opening's and not the fight's)
    expect(withThem).toContain('In the battle after that (what a player sees as freezes): 0 pipelines in 0 bursts');
    const without = read(false);
    expect(without).toContain('(no twins of instanced kinds on it: tc.Speed.WarmTwins off, or a game without it)');
    expect(without).not.toContain('And twins of the battle');
  });

  it('flies the billed step run with both switches on, right after the run with the shelf alone, only in a game that has them', () => {
    expect(night).toContain('speed-twins-vin) if has "tc.Speed.WarmTwins" Campaign/TheaterSpeed.cpp; then once "$NOW$n" pipes "$n" "-TheaterSet=tc.Speed.WarmField=1,tc.Speed.WarmTwins=1$TELL"');
    expect(night).toMatch(/else out "\$n" "this game has no tc\.Speed\.WarmTwins yet \(the speed thread's twins not built in\)"; fi;;/);
    // (both of the game's lines printed from the flight's log)
    expect(night).toContain('grep -a -E "Land battle: the opening(\'s shelf held| hung)" "$O/gpu/$n.log"');
    const names = night.match(/^\[ \$# -gt 0 \] \|\| set -- (.+)$/m)![1].split(' ');
    expect(names[names.indexOf('speed-warm-vin') + 1]).toBe('speed-twins-vin');
    expect(night).toMatch(/^#   speed-twins-vin +5 min +DOES THE NEXT CURE WORK/m);
    // (one word for -TheaterSet, a comma between the variables)
    expect(night).not.toMatch(/-TheaterSet=[^" ]* -TheaterSet=/);
  });
});
