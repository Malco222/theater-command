// tc.Speed.FarHolesBare (the 3D game's land battles; waste, 25 December 2026). A shell's hole has no far level and no end
// distance, and a battle's holes pile up: the two recordings end with 912,000 and 1,112,000 triangles of holes, more than
// the whole field sends. 57 % of a hole's triangles and 70 % of its points are loose soil under a hand high (clods, specks
// of spray, lumps). With the switch on, a settled piece of the holes gets a second level of detail without that loose soil
// where it does not stand out from the soil it lies on, drawn from where the piece's nearest point is 250 m off (Battle/
// LandCraterFar.h). What is drawn is meant to be the same; the proof of that is Tools/land_crater_far/run.sh (the game's
// own LandCrater and LandCraterFar: both recordings played, every piece looked at every 30 s, corner by corner) and the
// pictures drawn both ways in eight lands (the header's figures).
//
// Here stands what that rests on in the sources: the switch is off as it comes and has no row; with it off nothing is
// asked of the holes and their meshes are made by the same lines; with it on only a piece of the holes gets the level,
// made of the piece itself and painted as it is; the level is taken by the piece's own bounds; the switch is asked once a
// frame, never for a piece; and Lay lays nothing differently for telling where a hole's loose soil lies.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { existsSync, readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand';
const read = (name: string): string => readFileSync(`${root}/Source/TheaterCommand/${name}`, 'utf8');
const far = read('Battle/LandCraterFar.h');
const farSwitch = read('Battle/LandCraterFar.cpp');
const crater = read('Battle/LandCrater.cpp');
const craterHead = read('Battle/LandCrater.h');
const battle = read('Battle/LandBattle.cpp');
const battleHead = read('Battle/LandBattle.h');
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
const settle = between(battle, 'void ALandBattle::SettleTorn()', 'void ALandBattle::PlayArmourEvents()');
const groundMesh = between(battle, 'static UStaticMesh* GroundMesh(', '(Speed, tc.Speed.FarHolesBare, Battle/LandCraterFar.h) GroundMesh with a second level');
const groundMeshFar = between(battle, 'static UStaticMesh* GroundMeshFar(', '\t\treturn Made;\n\t}');
const looseFaces = between(crater, 'size_t Field::LooseFaces(', 'bool Field::Lids(');

describe('the far shell holes without their loose soil', () => {
  it('its switch is off as it comes, in a file of its own, with three values and no row on the ship list', () => {
    expect(farSwitch).toMatch(/CVarFarHolesBare\(\s*TEXT\("tc\.Speed\.FarHolesBare"\), 0,/);
    expect(farSwitch).toContain('return Value <= 0 ? 0 : Value >= 2 ? 2 : 1;');
    expect(read('Campaign/TheaterSpeed.cpp')).not.toContain('FarHolesBare');
    expect(read('Release2Ship.cpp')).not.toContain('FarHolesBare');
    // (the level's maker knows no engine: the cloud test builds it with the field alone)
    expect(far).not.toMatch(/#include "(?!Battle\/LandField\.h")[^"]*"/);
    expect(far).not.toMatch(/\b(TArray|FString|UE_LOG|int32|TEXT\()/);
    expect(far).toContain('constexpr double From = 250.0;');
  });

  it('with the switch off nothing is asked of the holes and a piece\'s mesh is made by the same lines', () => {
    // (the one question, and everything made stands under it)
    expect(count(battle, 'LandCraterFar::Asked()')).toBe(1);
    // (asked and made once on the game's own thread, and once where tc.Speed.SettleAhead has the mesh made on another core:
    // tests/speed-settle-ahead.test.ts)
    expect(count(settle, '.LooseFaces(')).toBe(1);
    expect(count(battle, '.LooseFaces(')).toBe(2);
    expect(count(settle, 'LandCraterFar::Bare(')).toBe(1);
    expect(count(battle, 'LandCraterFar::Bare(')).toBe(2);
    expect(battle).toMatch(/if \(Piece\.Kind == 0 && FarHolesAsked != 0\)\s*\{\s*S\.Holes\.LooseFaces\(/);
    expect(settle).toMatch(/bool bBareMade = Ahead\.IsValid\(\) && Ahead->bBare;\s*if \(!Ahead\.IsValid\(\) && Piece->Kind == 0 && FarHolesAsked != 0\)\s*\{\s*std::vector<uint8_t> LooseTris;\s*bBareMade = S\.Holes\.LooseFaces\(\{ Piece->A, Piece->B \}, LooseTris\) > 0 && LandCraterFar::Bare\(\*M, LooseTris, Thin, BareHoles, BarePaint\);\s*\}/);
    expect(settle).toMatch(/UStaticMesh\* Shape = bBareMade \? LandParts::GroundMeshFar\(this, ShapeName, BothLevels, BothPaints, Ink, UnitsPerMetre, LandCraterFar::From, Filled\)\s*: LandParts::GroundMeshOf\(this, ShapeName, \*BothLevels\[0\], Ink, UnitsPerMetre, BothPaints\[0\], Filled\);/);
    // (the piece's own paint, asked as before and once)
    expect(settle).toContain(': Ink == GroundInk ? ThinOf(Piece->Kind, Piece->A, Piece->B, *M) : nullptr;');
    expect(count(settle, 'ThinOf(')).toBe(1);
    // (the one-level maker is as it was: it knows nothing of a far level, and nothing else calls the two-level one)
    expect(groundMesh).toContain('static UStaticMesh* GroundMesh(UObject* Owner, const FName& Name, const LandField::Mesh& M, UMaterialInterface* Ink, double U, const LandField::ThinPaint* Thin = nullptr)');
    for (const word of ['Far', 'ScreenSize', 'LandCraterFar']) expect(groundMesh, word).not.toContain(word);
    expect(count(battle, 'GroundMeshFar(')).toBe(2);
    // (the log: its line only with the switch on)
    expect(battle).toMatch(/if \(FarHolesAsked != 0\)\s*\{\s*\/\/[^\n]*\n\s*UE_LOG\(LogTheater, Display, TEXT\("Land battle: far holes bare \(tc\.Speed\.FarHolesBare %d\)/);
    expect(battleHead).toMatch(/int32 FarHolesAsked = 0, FarHolesMade = 0;\s*int64 FarHolesWholeTris = 0, FarHolesBareTris = 0;/);
  });

  it('gives the level to a piece of the holes alone, taken by the piece\'s own bounds from 250 m on', () => {
    // (the far level is the second of one mesh: one component and one draw a piece, as before; each level's points
    // made by the one-level maker's own function, the whole with the piece's paint and the far with its own)
    expect(settle).toContain('const LandField::Mesh* const BothLevels[2] = { Ahead.IsValid() ? &Ahead->Whole : M, Ahead.IsValid() ? &Ahead->Bare : &BareHoles };');
    expect(settle).toContain('const LandField::ThinPaint* const BothPaints[2] = { Thin, !Thin ? nullptr : Ahead.IsValid() ? &Ahead->BarePaint : &BarePaint };');
    expect(count(groundMeshFar, 'GroundPoint(Level, ')).toBe(1);
    expect(count(groundMeshFar, 'U, Paint[L])')).toBe(1);
    // (and the straight way's by the one-level maker's levels, one behind the other)
    expect(groundMeshFar).toContain('StraightMesh::Build(*Made, GroundLevelsFar(Each, Paint, U))');
    expect(battle).toMatch(/GroundLevels\(\*Each\[0\], U, Paint\[0\]\);\s*Straight\.Append\(GroundLevels\(\*Each\[1\], U, Paint\[1\]\)\);/);
    expect(groundMeshFar).toContain('Drawn->ScreenSize[1].Default = ScreenAt(Reach, FarFrom + Reach / FMath::Max(1e-6, U), U);');
    expect(count(settle, 'TornBaked.Add(Baked);')).toBe(1);
    // (2: made, never drawn; a turn between 1 and 2 reaches the pieces already baked, and only those with the level)
    expect(settle).toMatch(/if \(bBareMade\)\s*\{\s*\/\/[^\n]*\n\s*if \(FarHolesAsked != 1\)\s*\{\s*Baked->SetForcedLodModel\(1\);\s*\}/);
    expect(inOrder(settle, ['const int32 FarHolesNow = LandCraterFar::Asked();', 'if (FarHolesNow != FarHolesAsked)', 'const bool bHeldWhole = FarHolesNow != 1;',
      'Each.Value.Kind == 0 ? Each.Value.Baked.Get() : nullptr;', 'if (Levelled && Levelled->GetNumLODs() > 1)', 'Lies->SetForcedLodModel(bHeldWhole ? 1 : 0);', 'FarHolesAsked = FarHolesNow;',
      'if (!bTornBakes || TornHot.Num() == 0 || !State.IsValid())'])).toBe(true);
  });

  it('Lay lays nothing differently for telling where a hole\'s loose soil lies', () => {
    expect(craterHead).toContain('const std::function<bool(double X, double Y)>& Avoid = std::function<bool(double X, double Y)>(), uint32_t* OutLoose = nullptr);');
    const lay = between(crater, '\tvoid Lay(double X, double Y, const Size& S, const Soil& Paint, uint64_t Seed,', '\tstatic void LayBreach(');
    // (four numbers read off the mesh as it grows, and written once at the end)
    expect(inOrder(lay, ['const uint32_t ClodsFrom = static_cast<uint32_t>(Out.Points());', 'const uint32_t ClodsTo = static_cast<uint32_t>(Out.Points());', 'if (Pud > 0.0)',
      'const uint32_t LumpsFrom = static_cast<uint32_t>(Out.Points());', 'for (int I = 0; I < S.Lumps; ++I)', 'if (OutLoose)', 'Normals(Out, FirstPoint, FirstIndex);'])).toBe(true);
    expect(count(lay, 'OutLoose')).toBe(7);
    expect(count(crater, 'OutLoose')).toBe(7);
    expect(count(crater, 'H.Loose);')).toBe(1);
    expect(craterHead).toContain('uint32_t Loose[4] = { 0, 0, 0, 0 };');
  });

  it('leaves out only loose soil, and only where it does not stand out from the soil it lies on', () => {
    expect(craterHead).toContain('size_t LooseFaces(const Place& Where, std::vector<uint8_t>& Out);');
    expect(craterHead).toContain('static constexpr float LooseShowsOver = 40.0f;');
    expect(craterHead).toContain('float LooseShows[2] = { -1.0f, -1.0f };');
    // (a hole with no loose soil is passed by; a lot is measured once, against the hole's own points before its loose soil)
    expect(looseFaces).toContain('if (H.In.Patch != Where.Patch || H.In.Section != Where.Section || H.Loose[3] == 0)');
    expect(looseFaces).toContain('if (H.LooseShows[Half] < 0.0f)');
    expect(looseFaces).toContain('const size_t Rings0 = H.First, Rings1 = std::min(static_cast<size_t>(H.Loose[0]), Points);');
    expect(looseFaces).toMatch(/if \(H\.LooseShows\[Half\] > LooseShowsOver\)\s*\{\s*continue;/);
    expect(looseFaces).toContain('if (Lies[Tr[0]] || Lies[Tr[1]] || Lies[Tr[2]])');
    // (it reads the mesh and writes only the hole's own measure)
    expect(looseFaces).not.toMatch(/\.(Positions|Normals|Colours|Triangles)\.(push_back|insert|erase|clear|resize|assign|swap)\(/);
    // (the level: only the points the kept triangles use, each as it was)
    expect(far).toContain('if (Kept == 0 || Kept == Tris)');
    expect(far).toContain('OutM.Triangles.push_back(NewOf[M.Triangles[3 * T + C]]);');
  });

  it('has its cloud test beside it', () => {
    expect(existsSync(`${root}/Tools/land_crater_far/run.sh`)).toBe(true);
    const test = readFileSync(`${root}/Tools/land_crater_far/land_crater_far_test.cpp`, 'utf8');
    expect(test).toContain('#include "Battle/LandCraterFar.h"');
    for (const word of ['LandCrater::Lay(', 'Holes.LooseFaces(', 'LandCraterFar::Bare(', 'Words.Snow = 0.8;', 'ShowsOf(M, H, Half)']) {
      expect(test, word).toContain(word);
    }
  });
});
