// tc.Speed.TownsChanged (the campaign map's towns; waste, 25 December 2026). Whenever one town changes (a great city gets
// its civic plots as the first war opens, a yard of the great works is seated, a works is bombed), BuildTowns raises
// every town of the map again and lays every square of country they stand in afresh: on the whole world 892 towns in 277
// squares, 203 to 278 ms of the game's own thread on the MacBook Air and 48 to 120 ms more for handing the models over,
// twice within a few frames as a sitting's first war opens. With the switch on, the lists a square's mesh is laid from
// are summed, and a square whose sum is the one its mesh was last laid from, in the same two materials, is left standing.
//
// That the towns then stand exactly as with the switch off is held by Tools/towns_changed/run.sh, which builds the game's
// own lines and takes two tables through a whole sitting side by side. What stands here is what that run cannot see,
// because its stand-ins take these on trust: that a square's mesh is laid from nothing the sum leaves out, that no other
// line of the game lays, empties or re-dresses a square's mesh, that the two materials are made in one place only, and
// what the actor's own header keeps between two buildings.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { existsSync, readFileSync, readdirSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand/Source/TheaterCommand';
const tools = 'unreal/TheaterCommand/Tools/towns_changed';
const actor = (): string => readFileSync(`${root}/Campaign/CampaignMapActor.cpp`, 'utf8');
const header = (): string => readFileSync(`${root}/Campaign/CampaignMapActor.h`, 'utf8');

/** From the line that opens a function to the first line that closes one at its own depth. */
const body = (source: string, firstLine: string, close = '\n}\n'): string => {
  expect(source.split(firstLine).length - 1, firstLine).toBe(1);
  const from = source.indexOf(firstLine);
  const till = source.indexOf(close, from);
  expect(till, firstLine).toBeGreaterThan(from);
  return source.slice(from, till);
};

/** The places of these words in a text, each there once, in the order they are given. */
const inOrder = (text: string, words: string[]): void => {
  let last = -1;
  for (const word of words) {
    expect(text.split(word).length - 1, word).toBe(1);
    const at = text.indexOf(word);
    expect(at, word).toBeGreaterThan(last);
    last = at;
  }
};

/** A piece of code without its remarks. */
const bare = (code: string): string => code.replace(/\/\/[^\n]*/g, '');

const towns = (): string => body(actor(), '\nvoid ACampaignMapActor::BuildTowns()\n');
/** The actor's functions by their first lines, each with its lines: what stands between two lines that open a function. */
const functions = (): Map<string, string> => {
  const found = new Map<string, string>();
  const source = actor();
  const heads = [...source.matchAll(/\n[A-Za-z][^\n;]*\bACampaignMapActor::(\w+)\([^\n;]*\)[^\n;]*\n\{\n/g)];
  heads.forEach((head, index) => {
    const till = index + 1 < heads.length ? heads[index + 1].index! : source.length;
    found.set(head[1], (found.get(head[1]) ?? '') + source.slice(head.index!, till));
  });
  return found;
};

describe('only the squares of towns that changed are laid again (tc.Speed.TownsChanged)', () => {
  it('the switch is off as it comes, and no row of the ship list turns it on', () => {
    expect(actor()).toMatch(/TAutoConsoleVariable<int32> CVarTownsChanged\(\s*TEXT\("tc\.Speed\.TownsChanged"\), 0,/);
    expect(actor().split('CVarTownsChanged').length - 1).toBe(2); // (where it is made, and where BuildTowns reads it)
    expect(readFileSync(`${root}/Release2Ship.cpp`, 'utf8')).not.toContain('TownsChanged');
    const others = (readdirSync(root, { recursive: true }) as string[]).filter((name) => /\.(h|cpp)$/.test(name))
      .filter((name) => readFileSync(`${root}/${name}`, 'utf8').includes('tc.Speed.TownsChanged')).map((name) => name.replace(/\\/g, '/')).sort();
    expect(others).toEqual(['Campaign/CampaignMapActor.cpp', 'Campaign/CampaignMapActor.h', 'Campaign/TownSums.cpp', 'Campaign/TownSums.h']);
  });

  it('a square\'s mesh is laid from nine lists and two materials, and from nothing else', () => {
    const fill = bare(body(towns(), '\tauto Fill = [this, bTrim](UProceduralMeshComponent* Mesh, const FMiniatureMesh& Each, const FMiniatureMesh* Beside)\n', '\n\t};\n'));
    // (every word of it that names something: a new one is a new thing the mesh is laid from, and wants its place in the sum)
    const named = [...new Set(fill.match(/\b[A-Za-z_]\w*\b/g))].sort();
    expect(named).toEqual([
      'Beside', 'ClearAllMeshSections', 'Colors', 'CreateMeshSection', 'Each', 'FMiniatureMesh', 'FProcMeshTangent', 'FVector2D', 'Fill', 'Mesh', 'Normals', 'Num',
      'SceneryMaterial', 'Section', 'SetMaterial', 'TArray', 'TownMaterial', 'Triangles', 'Trim', 'UProceduralMeshComponent', 'Vertices',
      'auto', 'bTrim', 'const', 'false', 'if', 'int32', 'this',
    ]);
    expect([...new Set(fill.match(/\bEach\.\w+/g))].sort()).toEqual(['Each.Colors', 'Each.Normals', 'Each.Triangles', 'Each.Trim', 'Each.Vertices']);
    expect([...new Set(fill.match(/\bBeside->\w+/g))].sort()).toEqual(['Beside->Colors', 'Beside->Normals', 'Beside->Triangles', 'Beside->Vertices']);
    expect(fill).toContain('Mesh->SetMaterial(Section++, bTrim ? TownMaterial : SceneryMaterial);');
    expect(fill).toContain('Mesh->SetMaterial(Section, SceneryMaterial);');
    // (and bTrim is nothing but whether the painted material is there)
    expect(towns()).toContain('\tconst bool bTrim = TownMaterial != nullptr;\n');
  });

  it('the sum takes every one of those lists, the near square\'s with the coins beside it and the far square\'s by itself', () => {
    const sums = body(towns(), '\t\tParallelFor(NearModels.Num(), [&NearSums, &FarSums, &NearModels, &FarModels, &LooseModels, bTrim](int32 Index)\n', '\n\t\t});\n');
    expect(sums.match(/TownSums::Add\(Sum, [\w.]+\);|\w+Sums\[Index\] = Sum;|Sum = bTrim \? 1 : 0;|const FMiniatureMesh& \w+ = \w+\[Index\];/g)).toEqual([
      'const FMiniatureMesh& Each = NearModels[Index];',
      'const FMiniatureMesh& Beside = LooseModels[Index];',
      'Sum = bTrim ? 1 : 0;',
      'TownSums::Add(Sum, Each.Vertices);', 'TownSums::Add(Sum, Each.Triangles);', 'TownSums::Add(Sum, Each.Normals);', 'TownSums::Add(Sum, Each.Trim);', 'TownSums::Add(Sum, Each.Colors);',
      'TownSums::Add(Sum, Beside.Vertices);', 'TownSums::Add(Sum, Beside.Triangles);', 'TownSums::Add(Sum, Beside.Normals);', 'TownSums::Add(Sum, Beside.Colors);',
      'NearSums[Index] = Sum;',
      'const FMiniatureMesh& High = FarModels[Index];',
      'Sum = bTrim ? 1 : 0;',
      'TownSums::Add(Sum, High.Vertices);', 'TownSums::Add(Sum, High.Triangles);', 'TownSums::Add(Sum, High.Normals);', 'TownSums::Add(Sum, High.Trim);', 'TownSums::Add(Sum, High.Colors);',
      'FarSums[Index] = Sum;',
    ]);
    // (the lists are of plain numbers with no gaps between an entry's parts, as the sum's header asks)
    const model = body(readFileSync(`${root}/Campaign/CampaignMiniatures.h`, 'utf8'), '\nstruct FMiniatureMesh\n', '\n};\n');
    for (const list of ['TArray<FVector> Vertices;', 'TArray<int32> Triangles;', 'TArray<FVector> Normals;', 'TArray<FColor> Colors;', 'TArray<FVector2D> Trim;']) {
      expect(model, list).toContain(`\t${list}`);
    }
  });

  it('a sum is believed only with the switch on, of the same two materials, and of a mesh laid by the building before', () => {
    const built = towns();
    inOrder(built, [
      '\tconst double RaisedAt = FPlatformTime::Seconds();\n',
      '\tconst bool bSquaresKept = bSquares && CVarTownsChanged.GetValueOnGameThread() != 0;\n',
      '\tif (!bSquaresKept || TownSumsTrim.Get() != TownMaterial.Get() || TownSumsPlain.Get() != SceneryMaterial.Get())\n\t{\n\t\tTownSquareSums.Reset();\n\t\tTownFarSquareSums.Reset();\n\t}\n',
      '\tTownSquareSums.SetNum(FMath::Min(TownSquareSums.Num(), TownSquares.Num()));\n',
      '\tTownFarSquareSums.SetNum(FMath::Min(TownFarSquareSums.Num(), TownFarSquares.Num()));\n',
      '\tif (bSquaresKept)\n\t{\n\t\tNearSums.SetNumZeroed(NearModels.Num());\n\t\tFarSums.SetNumZeroed(FarModels.Num());\n',
      '\t\tUProceduralMeshComponent* const NearMesh = bSquares ? SquareMesh(TownSquares, Index, false) : TownMesh.Get();\n',
      '\t\tif (!bSquaresKept || !TownSquareSums.IsValidIndex(Index) || TownSquareSums[Index] != NearSums[Index])\n\t\t{\n\t\t\tFill(NearMesh, NearModels[Index], &LooseModels[Index]);\n',
      '\t\tUProceduralMeshComponent* const FarMesh = bSquares ? SquareMesh(TownFarSquares, Index, true) : TownFarMesh.Get();\n',
      '\t\tif (!bSquaresKept || !TownFarSquareSums.IsValidIndex(Index) || TownFarSquareSums[Index] != FarSums[Index])\n\t\t{\n\t\t\tFill(FarMesh, FarModels[Index], nullptr);\n',
      '\tTownSquareSums = MoveTemp(NearSums); // (none with the switch off)\n\tTownFarSquareSums = MoveTemp(FarSums);\n\tTownSumsTrim = TownMaterial.Get();\n\tTownSumsPlain = SceneryMaterial.Get();\n',
      // (the squares beyond this building's are emptied after the sums are set, so none is kept of them)
      '\tfor (int32 Index = bSquares ? NearModels.Num() : 0; Index < TownSquares.Num(); ++Index)\n',
      '\tfor (int32 Index = bSquares ? FarModels.Num() : 0; Index < TownFarSquares.Num(); ++Index)\n',
    ]);
    // (Fill is called at those two places and nowhere else, and the sums are touched by BuildTowns alone)
    expect(bare(built).match(/\bFill\(/g)).toHaveLength(2);
    for (const kept of ['TownSquareSums', 'TownFarSquareSums', 'TownSumsTrim', 'TownSumsPlain']) {
      expect(actor().split(kept).length, kept).toBe(built.split(kept).length);
    }
    // (what the header keeps: the materials by weak pointers, so that one collected and another made in its place is another)
    expect(header()).toContain('\tTArray<uint64> TownSquareSums, TownFarSquareSums;\n\tTWeakObjectPtr<UMaterialInstanceDynamic> TownSumsTrim, TownSumsPlain;\n');
    expect(header()).toContain('\tTObjectPtr<UMaterialInstanceDynamic> SceneryMaterial;\n');
    expect(header()).toMatch(/\tTObjectPtr<UMaterialInstanceDynamic> TownMaterial;/);
  });

  it('no other line of the game lays, empties or dresses a square\'s mesh, or makes the two materials', () => {
    // (the two lists of meshes by their names; not the switch tc.Speed.TownSquares or the function that reads it)
    const squares = /(?<![.:])\bTown(Far)?Squares\b(?!\()/;
    // (the squares' meshes are named in these functions and no others; outside BuildTowns they are shown, hidden, moved beside the view and told of shadows)
    const users = [...functions()].filter(([, lines]) => squares.test(lines)).map(([name]) => name).sort();
    expect(users).toEqual(['BuildTowns', 'SetTownShadows', 'ShowTownForm', 'SquaresRound', 'UpdateForCamera']);
    for (const name of ['SetTownShadows', 'ShowTownForm', 'SquaresRound']) {
      const lines = functions().get(name)!;
      expect(lines, name).not.toMatch(/Town(Far)?Squares\.(Reset|Empty|RemoveAt|SetNum|Add|Pop)|DestroyComponent/);
      expect([...new Set(lines.match(/\bSquare->\w+/g))].sort().join(' '), name).toMatch(/^(Square->(Bounds|GetRelativeLocation|SetRelativeLocation|SetVisibility|SetCastShadow) ?)+$/);
    }
    // (the camera's function is long and lays other meshes; of a town's square it takes only its bounds and its being shown)
    const camera = functions().get('UpdateForCamera')!;
    expect(camera).not.toMatch(/Town(Far)?Squares\.(Reset|Empty|RemoveAt|SetNum|Add|Pop)/);
    const spread = body(camera, '\t\t\t\tUProceduralMeshComponent* Near = TownSquares.IsValidIndex(Next.Value) ? TownSquares[Next.Value].Get() : nullptr;\n', '\n\t\t\t}\n');
    expect(spread.match(/\b(Near|Far)->\w+/g)!.every((call) => /->SetVisibility$/.test(call))).toBe(true);
    // (nothing outside the actor's own file names them at all)
    const outside = (readdirSync(root, { recursive: true }) as string[]).filter((name) => /\.(h|cpp)$/.test(name))
      .filter((name) => squares.test(readFileSync(`${root}/${name}`, 'utf8'))).map((name) => name.replace(/\\/g, '/')).sort();
    expect(outside).toEqual(['Campaign/CampaignMapActor.cpp', 'Campaign/CampaignMapActor.h']);
    // (the two materials are made in LoadMaterials alone: a square laid with one wears it until that function runs again)
    const makers = [...functions()].filter(([, lines]) => /\b(TownMaterial|SceneryMaterial) = /.test(lines)).map(([name]) => name);
    expect(makers).toEqual(['LoadMaterials']);
  });

  it('the log tells of every building where its time went, with the switch off too', () => {
    const built = towns();
    inOrder(built, [
      '\tconst double BuildBegan = FPlatformTime::Seconds();',
      '\tconst double RaisedAt = FPlatformTime::Seconds();\n',
      '\tconst double SummedAt = FPlatformTime::Seconds();\n',
      '\tconst double LaidAt = FPlatformTime::Seconds();\n',
      'TEXT("Towns built in %.0f ms: raised in %.0f, summed in %.0f, %d of %d squares laid again in %.0f (tc.Speed.TownsChanged %s), their grounds, flags and lights in %.0f")',
    ]);
    expect(built.trimEnd().endsWith('bSquaresKept ? TEXT("on") : TEXT("off"), (FPlatformTime::Seconds() - LaidAt) * 1000.0);')).toBe(true);
  });

  it('the sum is the game\'s own few lines, with no state of its own, and its proof is in the tree', () => {
    const sum = readFileSync(`${root}/Campaign/TownSums.cpp`, 'utf8');
    expect(sum.match(/#include [^\n]+/g)).toEqual(['#include "Campaign/TownSums.h"']);
    expect(sum).not.toMatch(/\bstatic\b|\bthread_local\b/);
    expect(bare(sum).match(/\n\S[^\n]*\n\{/g)).toEqual(['\nnamespace\n{', '\nuint64 TownSums::Of(const void* Data, uint64 Bytes, uint64 Seed)\n{']);
    const add = body(readFileSync(`${root}/Campaign/TownSums.h`, 'utf8'), '\tvoid Add(uint64& Sum, const TArray<T>& List)\n', '\n\t}\n');
    inOrder(add, ['const uint64 Count = static_cast<uint64>(List.Num());', 'Sum = Of(&Count, sizeof(Count), Sum);', 'if (Count > 0)', 'Sum = Of(List.GetData(), Count * sizeof(T), Sum);']);
    for (const file of ['run.sh', 'cut.py', 'towns_proof.cpp', 'town_side.cpp', 'towns_wire.h', 'sum_check.cpp', 'shim/CoreMinimal.h', 'shim/shim.cpp']) {
      expect(existsSync(`${tools}/${file}`), file).toBe(true);
    }
    // (the proof cuts BuildTowns whole out of this very file, and builds the sum's own file)
    expect(readFileSync(`${tools}/cut.py`, 'utf8')).toContain('function("void ACampaignMapActor::BuildTowns()")');
    expect(readFileSync(`${tools}/run.sh`, 'utf8')).toMatch(/for File in TownSums /);
  });
});
