// tc.Speed.AirSkyOnce and tc.Speed.AirSkyTrim (the 3D game's air battles; waste, 25 December 2026). An air battle's clouds
// are one mesh the graphics chip turns to the eye. It held both faces of every triangle, so every puff was painted twice
// running, and all 576,000 of its triangles went to the chip every frame though a raid's sky fills a fifth to a half of
// its room. The land battle has had the cure for both since 23 and 24 December (tc.Speed.SkyTrim, tc.Speed.SkyOnce);
// these are the air battle's twins, in a file of their own (Battle/AirBattleSkyLean.cpp). What is drawn is the same.
//
// Here stands what that rests on in the sources: both off as they come, and off is the mesh LaySky always made; an older
// material painted twice as ever; the triangles and the strength turned together; the pieces drawn following the puffs
// laid in the same frame, after the eye is set; and none left out but by the lens's own word, through the battle's own
// eye. The triangles, the two coats against the one, the slots past the puffs laid and the lens are held by
// Tools/air_sky_lean/run.sh, with the game's own AirSky and the text the chip runs.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { existsSync, readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand';
const read = (name: string): string => readFileSync(`${root}/Source/TheaterCommand/${name}`, 'utf8');
const lean = read('Battle/AirBattleSkyLean.cpp');
const air = read('Battle/AirBattle.cpp');
const between = (text: string, from: string, to: string): string => {
  const a = text.indexOf(from);
  expect(a, from).toBeGreaterThan(-1);
  const b = text.indexOf(to, a + from.length);
  expect(b, to).toBeGreaterThan(a);
  return text.slice(a, b);
};
const open = between(lean, 'bool AAirBattle::SkyLeanOpen(', 'void AAirBattle::SkyLeanLay(');
const lay = between(lean, 'void AAirBattle::SkyLeanLay(', 'void AAirBattle::SkyLeanStep()');
const step = lean.slice(lean.indexOf('void AAirBattle::SkyLeanStep()'));
const laySky = between(air, 'void AAirBattle::LaySky()', 'void AAirBattle::');
const tick = between(air, 'void AAirBattle::Tick(float DeltaSeconds)', '\n}\n');
/** Where each of some words first stands in a text, each of them there, and in this order. */
const inOrder = (text: string, words: string[]): boolean => {
  const at = words.map((word) => {
    const found = text.indexOf(word);
    expect(found, word).toBeGreaterThanOrEqual(0);
    return found;
  });
  return at.every((each, k) => k === 0 || at[k - 1] < each);
};

describe('an air battle\'s clouds painted once and drawn only where there are puffs', () => {
  it('both switches are off as they come, in the air battle\'s own file, with no row on the ship list', () => {
    expect(lean).toMatch(/CVarAirSkyOnce\(\s*TEXT\("tc\.Speed\.AirSkyOnce"\), 0,/);
    expect(lean).toMatch(/CVarAirSkyTrim\(\s*TEXT\("tc\.Speed\.AirSkyTrim"\), 0,/);
    expect(read('Campaign/TheaterSpeed.cpp')).not.toContain('AirSky');
    expect(read('Release2Ship.cpp')).not.toContain('tc.Speed.AirSky');
  });

  it('with both off the battle makes the mesh itself, the one it always made, and nothing is laid or hidden', () => {
    // (LaySky's own lines, kept whole under the question)
    expect(laySky).toContain('const std::vector<int> Made = Laid.Triangles();');
    expect(laySky).toMatch(/if \(!SkyLeanOpen\(TurnedInk\)\)\s*\{\s*Clouds->CreateMeshSection\(0, Points, Triangles, Normals, Rings, Slots, TArray<FVector2D>\(\), TArray<FVector2D>\(\), TArray<FColor>\(\), TArray<FProcMeshTangent>\(\), false\);\s*Clouds->SetMaterial\(0, TurnedInk\);\s*\}\s*CloudInk = TurnedInk;/);
    expect(air.match(/SkyLeanOpen\(/g)).toHaveLength(1);
    // (the opening answers no before it lays anything, and takes the one mesh as shown)
    expect(inOrder(open, ['SkyPiecesShown = 1;', 'if (!bOne && !AirSkyLean::Trim())\n\t{\n\t\treturn false;\n\t}', 'SkyLeanLay(AirSkyLean::Trim(), bOne, Ink);\n\treturn true;'])).toBe(true);
    // (a frame with nothing turned and the mesh whole ends before any piece is counted or hidden)
    expect(inOrder(step, ['if (AirSkyLean::Trim() != bSkyPieces || bWantOne != bSkyOneFace)', 'if (!bSkyPieces)\n\t{\n\t\treturn;\n\t}', 'Laid.PiecesLaid()', 'SetMeshSectionVisible('])).toBe(true);
    // (and turned back to both off while a battle stands, it is LaySky's mesh again: its own triangles, one piece)
    expect(lay).toContain(': bOneFace ? AirSky::Painter(Laid.Sides()).Triangles(Laid.Room(), true) : Laid.Triangles();');
    expect(lay).toContain('const int32 Sections = bPieces ? Laid.Pieces() : 1;');
    expect(lay).toContain('Clouds->ClearAllMeshSections();');
  });

  it('paints an older material twice, as ever, and says so once', () => {
    expect(open).toContain('bSkyOnceKnown = Ink && Ink->K2_GetScalarParameterValue(TEXT("Twice")) > 0.5f;');
    expect(open).toContain('const bool bOne = bSkyOnceKnown && AirSkyLean::Once();');
    expect(step).toContain('const bool bWantOne = bSkyOnceKnown && AirSkyLean::Once();');
    expect(lean.match(/TC_REBUILD=M_CloudTurned/g)).toHaveLength(2);
    expect(step).toContain('if (AirSkyLean::Once() && !bSkyOnceKnown && !bSkyOnceSaid)');
  });

  it('turns the triangles and the strength together', () => {
    expect(lay).toContain('bPieces ? Laid.PieceTriangles(Section, bOneFace)');
    expect(lay).toMatch(/if \(bSkyOnceKnown\)\s*\{\s*Ink->SetScalarParameterValue\(TEXT\("Twice"\), bOneFace \? 0\.0f : 1\.0f\);\s*\}/);
    expect(lean.match(/SetScalarParameterValue\(/g)).toHaveLength(1);
    expect(inOrder(lay, ['Clouds->CreateMeshSection(Section,', 'bSkyPieces = bPieces;', 'bSkyOneFace = bOneFace;', 'SkyPiecesShown = Sections;', 'TEXT("Twice")'])).toBe(true);
    // (the air battle's own file still knows nothing of it: the speed thread's test of the land's switch asks that)
    expect(air).not.toContain('Twice');
  });

  it('asks each frame after the sky\'s table is laid and the eye is aimed and jolted, and from the ticker while the world is held', () => {
    expect(air.match(/SkyLeanStep\(\);/g)).toHaveLength(1);
    expect(inOrder(tick, ['AimEye(Real);', '\tDrawSky();', 'Eye->SetActorLocationAndRotation(Eye->GetActorLocation() + Jolt.Offset', '\tSkyLeanStep();', '\tTrailsShow();'])).toBe(true);
    expect(open).toMatch(/CreateWeakLambda\(this, \[this, Run\]\(float\)[\s\S]*if \(Run != SkyLeanRun \|\| !bSkyChip \|\| !Clouds\)\s*\{\s*return false;\s*\}[\s\S]*Around->IsPaused\(\)\)\s*\{\s*SkyLeanStep\(\);/);
  });

  it('draws the pieces the puffs laid reach into, and none only by the lens\'s word through the battle\'s own eye', () => {
    expect(step).toContain('int32 Want = FMath::Min(Laid.Pieces(), Laid.PiecesLaid());');
    expect(step).toContain('if (Want > 0 && Eye && Now - SkyLeanBegan > AirSkyLean::HoldFor && Controller && Controller->GetViewTarget() == Eye.Get())');
    expect(step).toMatch(/if \(!Laid\.AnySeen\(Field\(At\), State->Sky\.DriftAt\(State->Show\.AirNow\(\)\),[^\n]*\n\s*TanAcross \* 1\.05 \+ 0\.01, TanAcross \/ Aspect \* 1\.05 \+ 0\.01\)\)\s*\{\s*Want = 0;\s*\}/);
    expect(step.match(/Want = 0;/g)).toHaveLength(1);
    expect(step).toContain('Clouds->SetMeshSectionVisible(Piece, Piece < Want);');
    // (the same drift the sky is drawn by, and the same eye)
    expect(between(air, 'void AAirBattle::DrawSky()', 'void AAirBattle::')).toContain('const AirSky::Vec Drift = S.Sky.DriftAt(S.Show.AirNow());');
  });

  it('says in the log what it did, so that a flight proves a switch acted', () => {
    expect(lay).toContain('Air battle sky: every puff painted %s (tc.Speed.AirSkyOnce); the clouds\' mesh made in %d %s, %d triangles (tc.Speed.AirSkyTrim %s).');
    expect(step).toContain('%d of the mesh\'s %d pieces drawn, %d puffs laid of %d puffs\' room; none drawn in %d frames of %d (no cloud in the picture)');
  });

  it('has its cloud test beside it', () => {
    expect(existsSync(`${root}/Tools/air_sky_lean/run.sh`)).toBe(true);
    const test = readFileSync(`${root}/Tools/air_sky_lean/air_sky_lean_test.cpp`, 'utf8');
    expect(test).toContain('#include "air_sky_chip.h"');
    expect(test).toContain('Ch.PieceTriangles(Piece, true)');
    expect(test).toContain('Ch.AnySeen(Eye, Drift, Ahead, Across, Up, One[1], One[0])');
  });
});
