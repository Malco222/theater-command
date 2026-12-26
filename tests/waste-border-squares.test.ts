// tc.Speed.BordersSquares (the 3D game's campaign map; waste, 26 December 2026). The frontiers and province lines of the
// whole world are 469,082 points in one model. One province that changed hands had two or three of its three sections
// laid again whole and every point of the model turned over for the graphics chip: frames of 89 to 105 ms on the Mac.
// With the switch on, the lines are laid in a section for each kind of line and square of country, only the sections with
// an edge that changed are laid again (Campaign/CampaignMapActor.cpp), and the still mesh hands over only those
// (UTheaterStillMesh::KeepBeside).
//
// That the same lines stand in every picture is tried on stand-ins of the engine, with these very functions and the
// game's own chart: unreal/TheaterCommand/Tools/border_squares/run.sh. Here stands what that rests on in the sources:
// off as it comes, and then laid as before; read each time the lines are laid; and everything that has a kind of line
// laid again whole has its squares laid again too, with their twin over the world's seam.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { existsSync, readdirSync, readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const game = 'unreal/TheaterCommand';
const root = `${game}/Source/TheaterCommand`;
const at = (file: string): string => readFileSync(`${root}/${file}`, 'utf8');
const map = at('Campaign/CampaignMapActor.cpp');
const still = at('Campaign/TheaterStillMesh.cpp');
const body = (name: string): string => {
  const a = map.search(new RegExp(`^[\\w:<>*& ]+ ACampaignMapActor::${name}\\(`, 'm'));
  expect(a, name).toBeGreaterThan(-1);
  return map.slice(a, map.indexOf('\n}\n', a) + 3);
};

describe('a province that changes hands has only the lines near it laid again', () => {
  it('the switch is off as it comes, and is read each time the lines are laid and nowhere else', () => {
    expect(map).toMatch(/TAutoConsoleVariable<int32> CVarBordersSquares\(\s*TEXT\("tc\.Speed\.BordersSquares"\), 0,/);
    expect(map.match(/CVarBordersSquares\./g)).toHaveLength(1);
    const build = body('BuildBorders');
    // (it rests on the kept lines, and on the points that they keep: without either the lines are laid as they were)
    expect(build).toMatch(/const bool bKeepLines = TheaterSpeed::BordersKept\(\) && TheaterSpeed::KeptHeights\(\);\s*SetBordersInSquares\(bKeepLines && CVarBordersSquares\.GetValueOnGameThread\(\) != 0\);/);
    expect(build).toMatch(/if \(bBordersInSquares\)\s*\{\s*BuildBordersInSquares\(\);\s*return;\s*\}\s*if \(bKeepLines\)\s*\{\s*BuildBordersKept\(\);\s*return;/);
    expect(at('Campaign/CampaignMapActor.h')).toMatch(/bool bBordersInSquares = false;/);
    // No row, and not on the ship list: Brian is shown nothing new by it.
    expect(at('Release2Ship.cpp')).not.toContain('BordersSquares');
  });

  it('the kinds of line lie in their order, and a section is in the ink of its kind', () => {
    const lay = body('BuildBordersInSquares');
    expect(lay).toContain('const int32 Line = Section / Squares;');
    expect(lay).toContain('BorderSquareEdges[Section % Squares]');
    expect(lay).toContain('Into.Commit(BorderMesh, Section, bNational ? InkMaterial : Line == 2 ? ProvincePaleInk : ProvinceInk)');
    // (the inks and which country is dark: word for word as the lines are laid in three sections)
    for (const same of [
      'const FColor NationalInk = FromHex(TEXT("1E1612")).ToFColor(true);',
      'const FColor RegionInk = FromHex(TEXT("1E1814")).ToFColor(false);',
      'const FColor RegionInkPale = FromHex(TEXT("F4E8CC")).ToFColor(false);',
      'Whose && (0.30f * Whose->Color.R + 0.59f * Whose->Color.G + 0.11f * Whose->Color.B) / 255.0f < 0.42f ? 1 : 0;',
    ]) {
      expect(lay).toContain(same);
      expect(body('BuildBordersKept')).toContain(same);
    }
    // (and each ribbon by the one function, whichever way it is laid)
    expect(map.match(/\bAddBorderEdge\(/g)).toHaveLength(3);
  });

  it('whatever has a whole kind of line laid again has its squares laid again', () => {
    for (const name of ['ForgetBorderEdges', 'KeepBorderScale', 'SetBordersInSquares']) {
      expect(body(name), name).toMatch(/bBorderLineStale|bStale/);
      expect(body(name), name).toContain('BorderSquareStale');
    }
    expect(body('LearnBorderEdges')).toContain('BorderSquareEdges.Reset();');
    expect(body('SquareBorderEdges')).toContain('BorderSquareStale.Init(true, 3 * BorderSquareEdges.Num());');
    // (nobody else makes the lines stale: a new place would have to say so of the squares too)
    const places = [...map.matchAll(/^[\w:<>*& ]+ ACampaignMapActor::(\w+)\([^;]*?\)(?: const)?\n\{[\s\S]*?\n\}\n/gm)].filter((found) => /bBorderLineStale/.test(found[0])).map((found) => found[1]);
    expect(places.sort()).toEqual(['BuildBorders', 'BuildBordersKept', 'ForgetBorderEdges', 'KeepBorderScale', 'LearnBorderEdges', 'SetBordersInSquares']);
  });

  it('the twin over the seam is laid again by section, and the keeper goes by the builder\'s word', () => {
    expect(body('BuildBordersInSquares')).toMatch(/if \(BorderSeamLaid\.IsValidIndex\(Section\)\)\s*\{\s*BorderSeamLaid\[Section\] = false;/);
    expect(body('LayOverSeam')).toContain('const bool bInSquares = Of == BorderMesh.Get() && bBordersInSquares;');
    expect(body('KeepSeamTwins')).toContain('const int32 LookedAt = Of == BorderMesh.Get() && bBordersInSquares ? 0 : Sections;');
    // (so nobody but the borders' own builders may lay or clear a section of theirs)
    for (const file of readdirSync(`${root}/Campaign`).filter((name: string) => /\.(cpp|h|inl)$/.test(name) && !name.startsWith('CampaignMapActor.'))) {
      expect(at(`Campaign/${file}`), file).not.toMatch(/\bBorderMesh\b/);
    }
    const touched = [...map.matchAll(/^[\w:<>*& ]+ ACampaignMapActor::(\w+)\([^;]*?\)(?: const)?\n\{[\s\S]*?\n\}\n/gm)]
      .filter((found) => /\bBorderMesh->(Clear|Create|Update)|Commit\(BorderMesh/.test(found[0]))
      .map((found) => found[1]);
    expect(touched.sort()).toEqual(['BuildBorders', 'BuildBordersInSquares', 'BuildBordersKept', 'SetBordersInSquares', 'SquareBorderEdges']);
  });

  it('the still mesh keeps buffers beside the editing copy only for a model told so, and knows a changed section by itself', () => {
    expect(map.match(/UTheaterStillMesh::KeepBeside\(/g)).toHaveLength(3); // (the lines and their twin as the switch turns, and the twin as it is made)
    expect(still).toMatch(/constexpr uint8 AsFilled = 2;/);
    expect(still.match(/SectionLocalBox\.IsValid = AsFilled;/g)).toHaveLength(1);
    expect(still).toContain('return bBeside ? IsAsFilled(Section) : GivenBack(Section);');
    // (one that has given its editing copy back, or whose sections turn in their buffers, is left as it is)
    expect(still).toMatch(/if \(!Still \|\| Still->bTurns \|\| \(Still->Keeps && !Still->Keeps->bBeside\) \|\| \(Still->Keeps != nullptr\) == bKeep\)\s*\{\s*return;/);
  });

  it('the trial is in the tree and is of the game\'s own functions', () => {
    const tool = `${game}/Tools/border_squares`;
    for (const file of ['run.sh', 'cut.py', 'chart.py', 'table.h', 'map_side.cpp', 'border_test.cpp']) {
      expect(existsSync(`${tool}/${file}`), file).toBe(true);
    }
    const run = readFileSync(`${tool}/run.sh`, 'utf8');
    expect(run).toContain('Campaign/TheaterStillMesh.cpp');
    expect(run).toContain('-Wshadow');
    expect(run).toContain('-fsanitize=address,undefined');
    const cut = readFileSync(`${tool}/cut.py`, 'utf8');
    for (const name of ['BuildBorders', 'BuildBordersKept', 'BuildBordersInSquares', 'SetBordersInSquares', 'SquareBorderEdges', 'ForgetBorderEdges', 'LayOverSeam', 'KeepSeamTwins']) {
      expect(cut, name).toContain(`'${name}'`);
    }
  });
});
