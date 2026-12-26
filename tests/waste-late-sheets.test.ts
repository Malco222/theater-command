// tc.Speed.LateSheets (the 3D game's campaign table; waste, 25 December 2026). The land's sheets are painted on other
// threads while the ground is built (TrueLand::Begin), but LoadMaterials, the very next thing BuildMap does, asked for
// the trees' sheet and the towns' at once, and asking waits for the painting: on the Mac "The campaign map's sheet of
// trees: painted in 1.35 s, 1.69 s of them waited for" at every launch. With the switch on the two pictures are given
// to their materials just before the towns and the woods are built, when the sheets are long painted.
//
// The table that stands is the same only while nothing looks at those two pictures in between: they are named to the
// woods' and towns' paints, and a paint's picture is first read when a frame or a studio picture is drawn. Here stands
// what that rests on. A studio picture taken inside the table's building, or a paint whose settings are copied to
// another before the sheets are laid, fails this test on purpose.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readdirSync, readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand/Source/TheaterCommand';
const map = (): string => readFileSync(`${root}/Campaign/CampaignMapActor.cpp`, 'utf8');

/** One of the map actor's own functions, whole. */
const part = (source: string, name: string): string => {
  const from = source.search(new RegExp(`\\n(?:void|bool) ACampaignMapActor::${name}\\(`));
  expect(from, name).toBeGreaterThan(0);
  const till = source.indexOf('\n}\n', from);
  expect(till, name).toBeGreaterThan(from);
  return source.slice(from, till);
};

const between = ['PaintGround', 'PrepareLand', 'BuildSeaMesh', 'BuildWorld', 'BuildBorders', 'BuildTable', 'BuildWarRoom', 'BuildSheetMargin'];

describe('the campaign table does not wait for the trees\' and towns\' painted sheets (tc.Speed.LateSheets)', () => {
  it('the switch is off as it comes and is read once, as the table\'s materials are loaded', () => {
    const source = map();
    expect(source).toMatch(/TAutoConsoleVariable<int32> CVarLateSheets\(\s*TEXT\("tc\.Speed\.LateSheets"\), 0,/);
    expect(source.match(/CVarLateSheets\./g)).toHaveLength(1);
    const load = part(source, 'LoadMaterials');
    expect(load).toMatch(/const bool bLateSheets = CVarLateSheets\.GetValueOnGameThread\(\) != 0;\s*bLeavesOwed = false;\s*bTrimOwed = false;/);
  });

  it('with the switch off the pictures are asked for where they always were', () => {
    const load = part(map(), 'LoadMaterials');
    expect(load).toMatch(/bLeavesOwed = bLateSheets;\s*if \(!bLateSheets\)\s*\{\s*WoodsMaterial->SetTextureParameterValue\(TEXT\("Leaves"\), TrueLand::LeafSheet\(\)\);\s*\}/);
    expect(load).toMatch(/UTexture2D\* TownsSheet = bLateSheets \? nullptr : TrueLand::TownSheet\(\);\s*if \(!bLateSheets\)\s*\{\s*TownMaterial->SetTextureParameterValue\(TEXT\("Trim"\), TownsSheet\);\s*\}/);
    expect(load).toMatch(/if \(!bLateSheets\)\s*\{\s*StudioTownMaterial->SetTextureParameterValue\(TEXT\("Trim"\), TownsSheet\);\s*\}/);
    expect(load.match(/TrueLand::\w+Sheet\(/g)).toEqual(['TrueLand::LeafSheet(', 'TrueLand::TownSheet(']);
  });

  it('what is owed is owed only where its paint was made: the trees\' with the painted woods, the towns\' with the towns\' two paints', () => {
    const load = part(map(), 'LoadMaterials');
    // (the woods' flag is raised in the very block that owes the leaves, and nowhere else)
    expect(load).toMatch(/WoodsMaterial = UMaterialInstanceDynamic::Create\(Painted, this\);[^}]*bLeavesOwed = bLateSheets;[^}]*\}\s*WoodsMaterial->SetScalarParameterValue\(TEXT\("Toward"\), [^\n]*\n\s*bTrueWoods = true;/);
    expect(load.match(/bTrueWoods = true;/g)).toHaveLength(1);
    expect(load.match(/bLeavesOwed = bLateSheets;/g)).toHaveLength(1);
    expect(load).toMatch(/TownMaterial = UMaterialInstanceDynamic::Create\(Painted, this\);\s*bTrimOwed = bLateSheets;/);
    expect(load.match(/bTrimOwed = bLateSheets;/g)).toHaveLength(1);
    expect(load).toMatch(/TownMaterial = nullptr;\s*StudioTownMaterial = nullptr;\s*if \(TrueLand::Towns\(\)\)/);
  });

  it('with it on they are given by the very same calls, and nothing is owed after', () => {
    const source = map();
    const lay = source.slice(source.indexOf('\tvoid LayOwedSheets('), source.indexOf('\n\t}\n', source.indexOf('\tvoid LayOwedSheets(')));
    expect(lay).toMatch(/if \(bLeavesOwed && Woods\)\s*\{\s*Woods->SetTextureParameterValue\(TEXT\("Leaves"\), TrueLand::LeafSheet\(\)\);\s*\}/);
    expect(lay).toMatch(/if \(bTrimOwed && \(Town \|\| StudioTown\)\)\s*\{\s*UTexture2D\* Sheet = TrueLand::TownSheet\(\);[^\n]*\s*if \(Town\)\s*\{\s*Town->SetTextureParameterValue\(TEXT\("Trim"\), Sheet\);\s*\}\s*if \(StudioTown\)\s*\{\s*StudioTown->SetTextureParameterValue\(TEXT\("Trim"\), Sheet\);\s*\}\s*\}/);
    expect(lay.match(/TrueLand::\w+Sheet\(/g)).toEqual(['TrueLand::LeafSheet(', 'TrueLand::TownSheet(']);
    expect(lay).toMatch(/bLeavesOwed = false;\s*bTrimOwed = false;\s*$/);
    // (those two sheets are asked for in these two places and nowhere else in the game)
    const all = readdirSync(`${root}/Campaign`)
      .concat(readdirSync(`${root}/Battle`).map((file: string) => `../Battle/${file}`))
      .filter((file: string) => /\.(cpp|h|inl)$/.test(file))
      .map((file: string) => readFileSync(`${root}/Campaign/${file}`, 'utf8'))
      .join('\n');
    expect(all.match(/, TrueLand::LeafSheet\(\)\)/g)).toHaveLength(2);
    // (the towns' sheet: once here and once there, since one picture serves both of the towns' paints. Each asking makes a
    // picture of its own of the same painted levels, about 11 MB on the chip, so a second asking is a second copy.)
    expect(all.match(/ = (?:bLateSheets \? nullptr : )?TrueLand::TownSheet\(\);/g)).toHaveLength(2);
    // (and each is made in one place: the asks above are of these)
    expect(all.match(/UTexture2D\* TrueLand::(?:LeafSheet|TownSheet)\(\)/g)).toHaveLength(2);
    expect(all.match(/TrueLand::(?:LeafSheet|TownSheet)\(/g)).toHaveLength(6);
  });

  it('the owed sheets are laid in the table\'s building, after the ground and just before the towns and the woods', () => {
    const build = part(map(), 'BuildMap');
    const order = ['TrueLand::Begin();', '\tLoadMaterials();', '\tTerrain.Build(Data, CVarHeightsOnce.GetValueOnGameThread());', '\tPaintGround();', '\tPrepareLand();', '\tBuildSeaMesh();', '\tBuildWorld();', '\tBuildBorders();', '\tBuildTable();', '\tBuildSheetMargin();', '\tLayOwedSheets(bTrueWoods ? WoodsMaterial.Get() : nullptr, TownMaterial.Get(), StudioTownMaterial.Get());', '\tBuildTowns();', '\tBuildParade();', '\tBuildTrees();'];
    let at = -1;
    for (const step of order) {
      const next = build.indexOf(step, at + 1);
      expect(next, step).toBeGreaterThan(at);
      at = next;
    }
    expect(build).toMatch(/LayOwedSheets\(bTrueWoods \? WoodsMaterial\.Get\(\) : nullptr, TownMaterial\.Get\(\), StudioTownMaterial\.Get\(\)\);\n\tBuildTowns\(\);/);
    // (nothing leaves the building between the two: what is owed is always laid)
    const gap = build.slice(build.indexOf('\tLoadMaterials();'), build.indexOf('\tLayOwedSheets('));
    expect(gap).not.toMatch(/\breturn\b/);
    expect(map().match(/[^a-zA-Z]LayOwedSheets\(/g)).toHaveLength(2);
    expect(map().match(/[^a-zA-Z:]LoadMaterials\(\);/g)).toHaveLength(1);
  });

  it('no picture is taken and no paint is copied while the sheets are owed', () => {
    const source = map();
    // (the studio's camera is the only thing that draws outside a frame, and the table's building never asks it)
    expect(source.match(/CaptureScene\(\)/g)).toHaveLength(1);
    expect(part(source, 'TakeStudioPicture')).toContain('Camera->CaptureScene();');
    for (const name of between) {
      const body = part(source, name);
      expect(body, name).not.toContain('TakeStudioPicture(');
      expect(body, name).not.toMatch(/CaptureScene/);
    }
    // (a paint whose settings are copied to another takes its pictures as they stand then: none of these three is)
    for (const file of readdirSync(`${root}/Campaign`).filter((name: string) => /\.(cpp|h|inl)$/.test(name))) {
      const text = readFileSync(`${root}/Campaign/${file}`, 'utf8');
      expect(text, file).not.toMatch(/Copy(?:ParameterOverrides|MaterialUniformParameters|InterpParameters)\((?:WoodsMaterial|TownMaterial|StudioTownMaterial)/);
      expect(text, file).not.toMatch(/K2_CopyMaterialInstanceParameters\((?:WoodsMaterial|TownMaterial|StudioTownMaterial)/);
      expect(text, file).not.toMatch(/UMaterialInstanceDynamic::Create\((?:WoodsMaterial|TownMaterial|StudioTownMaterial)\b/);
    }
  });
});
