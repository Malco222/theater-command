// tc.Speed.MapRuns (the 3D game's campaign map; waste, 26 December 2026). The rivers, frontiers, railways, field works
// and buildings are one model each over the whole world, and Unreal leaves out a model only when all of it is out of the
// picture, so the graphics chip was sent every one of them whole at every height. With the switch on, their triangles are
// kept as they are and in their order, and only the stretches of that list that may be in the picture are sent
// (Campaign/MapRuns.h, Campaign/TheaterStillMesh.cpp).
//
// That the same triangles stand in every picture is tried on stand-ins of the engine: unreal/TheaterCommand/Tools/
// map_runs/run.sh. Here stands what that rests on in the sources: off as it comes, and then nothing is made otherwise;
// which models it is for; that a model that throws a shadow or whose material moves its points is left whole; and that the
// rivers, which are shown, hidden and painted again in place, are never handed to the two engine calls that take a
// model's proxy for the engine's own.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { existsSync, readdirSync, readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const game = 'unreal/TheaterCommand';
const root = `${game}/Source/TheaterCommand`;
const at = (file: string): string => readFileSync(`${root}/${file}`, 'utf8');
const still = at('Campaign/TheaterStillMesh.cpp');
const map = at('Campaign/CampaignMapActor.cpp');
const between = (text: string, from: string, to: string): string => {
  const a = text.indexOf(from);
  expect(a, from).toBeGreaterThan(-1);
  const b = text.indexOf(to, a + from.length);
  expect(b, to).toBeGreaterThan(a);
  return text.slice(a, b);
};
const list = (name: string): string[] => {
  const found = still.match(new RegExp(`const TCHAR\\* const ${name}\\[\\] = \\{([^}]*)\\};`));
  expect(found, name).not.toBeNull();
  return [...(found as RegExpMatchArray)[1].matchAll(/TEXT\("([^"]+)"\)/g)].map((kind) => kind[1]);
};

describe("the campaign map's whole-map models are sent only as far as they are in the picture", () => {
  it('the switch is off as it comes, and with it off no model is made or drawn in another way', () => {
    expect(still).toMatch(/TAutoConsoleVariable<int32> CVarMapRuns\(\s*TEXT\("tc\.Speed\.MapRuns"\), 0,/);
    expect(still).toMatch(/turn between 1 and 2 at any time[^"]*"\),\s*ECVF_RenderThreadSafe\);/);
    // Where it is read: as a proxy is made, as a frame is drawn (twice), and as the rivers are made.
    expect(still.match(/CVarMapRuns\./g)).toHaveLength(4);
    expect(still).toMatch(/bByRuns = CVarMapRuns\.GetValueOnAnyThread\(\) != 0 && !Component->CastShadow && !MaterialRelevance\.bUsesWorldPositionOffset\s*&& !MaterialRelevance\.bUsesDisplacement && ByRuns\(/);
    expect(still).toMatch(/const bool bAfresh = bTurns \|\| \(bByRuns && CVarMapRuns\.GetValueOnAnyThread\(\) == 1\);/);
    expect(still).toMatch(/Result\.bStaticRelevance = !bAfresh;\s*Result\.bDynamicRelevance = bAfresh;/);
    const making = between(still, 'UTheaterStillMesh* UTheaterStillMesh::MakeTurning(', '\n}\n');
    expect(making).toMatch(/if \(CVarMapRuns\.GetValueOnGameThread\(\) == 0\)\s*\{\s*return nullptr;/);
    expect(still.match(/bTurns = true;/g)).toHaveLength(1);
    // (a list is cut only for a model it is for)
    expect(still).toMatch(/if \(bByRuns\)\s*\{\s*Made->Runs = MapRuns::Cut\(/);
    expect(still.match(/MapRuns::Cut\(/g)).toHaveLength(1);
    // No row, and not on the ship list: Brian is shown nothing new by it.
    expect(at('Release2Ship.cpp')).not.toContain('MapRuns');
  });

  it('it is for the models that cover the whole world, each a still mesh that throws no shadow', () => {
    const kinds = list('RunKinds');
    expect([...kinds].sort()).toEqual(['Borders', 'Buildings', 'OverSeam', 'Railways', 'RiverDamp', 'Rivers', 'Works']);
    // (not the squares that give their editing copy back: Unreal leaves those out one by one)
    const lean = list('LeanKinds');
    expect(kinds.filter((kind) => lean.includes(kind))).toEqual([]);
    for (const kind of ['Borders', 'Railways', 'Works', 'Buildings']) {
      expect(map).toContain(`MakeStill(TEXT("${kind}"), false);`);
    }
    expect(map).toMatch(/UTheaterStillMesh::Make\(this, TEXT\("RiverDamp"\)\)/);
    expect(map.match(/UTheaterStillMesh::Make\(this, TEXT\("OverSeam"\)\)/g)).toHaveLength(1);
  });

  it('the rivers are swapped before the first is laid, and only with the switch on', () => {
    const swap = between(map, 'void ACampaignMapActor::MakeRiversTurn()', '\n}\n');
    expect(swap).toMatch(/RiverMesh->GetNumSections\(\) == 0 \? UTheaterStillMesh::MakeTurning\(this, TEXT\("Rivers"\)\) : nullptr;\s*if \(!Turning\)\s*\{\s*return;/);
    // (made as the table's constructor makes the plain one)
    for (const line of ['SetupAttachment(Root);', 'bUseAsyncCooking = false;', 'SetCollisionEnabled(ECollisionEnabled::NoCollision);', 'SetCastShadow(false);', 'RegisterComponent();']) {
      expect(swap).toContain(`Turning->${line}`);
    }
    expect(map).toContain('RiverMesh = MakeMesh(TEXT("Rivers"), false);');
    const build = between(map, 'bool ACampaignMapActor::BuildMap()', '\n}\n');
    expect(build.indexOf('MakeRiversTurn();')).toBeGreaterThan(0);
    // (as the table is built: the rivers are laid later, on the ground that is built here)
    expect(build.indexOf('MakeRiversTurn();')).toBeLessThan(build.indexOf('Terrain.Build(Data'));
    expect(build).not.toContain('BuildWaterways();');
    expect(map.match(/MakeRiversTurn\(\);/g)).toHaveLength(1);
  });

  it('a model whose sections turn is never handed to the engine\'s own two calls', () => {
    // Those take the proxy for the engine's own without asking. In the still mesh's file they are behind the question.
    const show = between(still, 'void UTheaterStillMesh::ShowSection(', '\n}\n');
    expect(show).toMatch(/if \(!Turns\(Mesh\)\)\s*\{\s*Mesh->SetMeshSectionVisible\(Section, bShown\);\s*return;/);
    expect(still.match(/->(?:SetMeshSectionVisible|UpdateMeshSection)\(/g)).toHaveLength(1);
    const paint = between(still, 'bool UTheaterStillMesh::PaintAgain(', '\n}\n');
    expect(paint).toMatch(/if \(!Turns\(Mesh\)\)\s*\{\s*return false;/);
    // (and it always has our proxy, whatever tc.Speed.StillMeshes says)
    expect(still).toMatch(/if \(!TheaterSpeed::StillMeshes\(\) && \(!Keeps \|\| Keeps->bBeside\) && !bTurns\)\s*\{\s*return Super::CreateSceneProxy\(\);/);
    // The map: the rivers and their twin go by ShowSection, and by UpdateMeshSection only where PaintAgain said no.
    for (const name of ['RiverMesh', 'Twin', 'Turning']) {
      expect(map).not.toMatch(new RegExp(`\\b${name}(?:\\.Get\\(\\))?->SetMeshSectionVisible\\(`));
    }
    const updates = [...map.matchAll(/\bRiverMesh->UpdateMeshSection\(/g)];
    expect(updates).toHaveLength(1);
    const before = map.slice(0, updates[0].index);
    expect(before.slice(before.lastIndexOf('if (UTheaterStillMesh::PaintAgain(RiverMesh, Section, Inks))'))).toMatch(/^if \([^\n]*\)\s*\{\s*continue;/);
    // (nobody else reaches a river: one owner)
    for (const file of readdirSync(`${root}/Campaign`).filter((name: string) => /\.(cpp|h|inl)$/.test(name) && !name.startsWith('CampaignMapActor.'))) {
      expect(at(`Campaign/${file}`), file).not.toMatch(/\bRiverMesh\b/);
    }
  });

  it('the cutting and the picking know no engine, and the trials are in the tree', () => {
    const runs = at('Campaign/MapRuns.h');
    expect([...runs.matchAll(/#include (.*)/g)].map((found) => found[1])).toEqual(['<algorithm>', '<cstddef>', '<cstdint>', '<cstring>', '<utility>', '<vector>']);
    expect(runs).not.toMatch(/\b(TArray|FString|FVector|UE_LOG|int32|TEXT\()/);
    const tool = `${game}/Tools/map_runs`;
    for (const file of ['run.sh', 'map_runs_test.cpp', 'still_runs_test.cpp', 'eye.h']) {
      expect(existsSync(`${tool}/${file}`), file).toBe(true);
    }
    const run = readFileSync(`${tool}/run.sh`, 'utf8');
    expect(run).toContain('Campaign/TheaterStillMesh.cpp'); // (the game's own file is what is compiled and tried)
    expect(run).toContain('-fsanitize=address,undefined');
    // The question asked of a box is the same in the game and in its trial, its room for the shaken picture too.
    expect(still).toContain('const double Room = 0.1 + 0.002 * FVector::Dist(Middle, Eye);');
    expect(readFileSync(`${tool}/map_runs_test.cpp`, 'utf8')).toContain('const double Room = 0.1 + 0.002 * std::sqrt(');
  });
});
