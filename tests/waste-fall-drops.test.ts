// The falling rain and snow hold only the drops that can show (the 3D game's land battles; waste, 25 December 2026). A
// layer's mesh was made whole (66,231 drops of rain, 90,938 of snow, four points a drop) and the chip folded away, every
// frame, each drop whose turn the battle's strength does not reach: more than half of them in a light rain's 0.45, three
// quarters in a drizzle. A drop's turn rises with its place in the mesh, so the drops a strength shows are the mesh's
// first ones, and the mesh is now made only that far (WeatherFall::Make's UpTo). What is drawn is the same to the bit;
// the proof of that is Tools/land_weather/run.sh (a cut mesh is the whole one's first drops, every drop left out is one
// the chip hides however its turn is rounded, and pictures from both are the same).
//
// Here stands what that rests on in the sources: the core's cut and its slack, the chip's test untouched, the engine's
// half (made for the battle's strength, made again whole if the strength rises), the word that makes them whole, and
// that it has no row and no switch (the same picture either way needs none).
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand';
const read = (name: string): string => readFileSync(`${root}/Source/TheaterCommand/${name}`, 'utf8');
const core = read('Effects/WeatherFallCore.cpp');
const coreHead = read('Effects/WeatherFallCore.h');
const chip = read('Effects/WeatherFallChip.inl');
const fall = read('Effects/WeatherFall.cpp');
const fallHead = read('Effects/WeatherFall.h');
const land = read('Battle/LandBattleWeather.cpp');
const proof = readFileSync(`${root}/Tools/land_weather/land_weather_test.cpp`, 'utf8');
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
const make = between(core, 'Mesh Make(const Layer& L, double Step, int MostDrops, uint64_t Seed, double UpTo)', '(the bounds: a box\'s side either way');
const setFall = between(fall, 'void FWeatherFall::SetFall(', 'void FWeatherFall::SetWind(');
const engineMake = between(fall, 'void FWeatherFall::Make()', 'void FWeatherFall::Clear()');
const makeFall = between(land, 'void ALandBattle::MakeFall()', 'UE_LOG(LogTheater, Display, TEXT("Land battle: %s"), *Fall->Said());');

describe('the falling rain and snow hold only the drops that can show', () => {
  it('the core makes a layer\'s first drops, as far as a strength can show them and a little further', () => {
    // (as it was for every caller that names no strength: the whole mesh)
    expect(coreHead).toContain('Mesh Make(const Layer& L, double Step, int MostDrops, uint64_t Seed, double UpTo = 1.0);');
    expect(coreHead).toContain('constexpr double TurnSlack = 1.0 / 1024.0;');
    // (anything that is not a number under 1 makes them all; under it, the strength and the slack)
    expect(make).toContain('const bool bAll = !(UpTo < 1.0);');
    expect(make).toContain('const double Under = bAll ? 2.0 : std::max(0.0, UpTo) + TurnSlack;');
    // (a drop's turn is what it was, by its place in the whole layer, and the cut is made before the drop is laid)
    expect(make).toContain('const float Turn = static_cast<float>((static_cast<double>(I) + Share(Seed, K + 6)) / std::max(1, N));');
    expect(inOrder(make, ['const int N = DropsIn(L, MostDrops);', 'M.Whole = N;', 'for (int I = 0; I < N; ++I)', 'const float Turn =', 'if (static_cast<double>(Turn) >= Under)', 'break;',
      'M.Points.insert(', 'M.Triangles.insert(', '++M.DropCount;'])).toBe(true);
    expect(count(make, 'break;')).toBe(1);
    // (nothing of a drop depends on the cut: its numbers are drawn by its own place, not in turn)
    expect(make).toContain('const uint64_t K = static_cast<uint64_t>(I) * 8;');
    expect(make).not.toMatch(/Share\(Seed, [^K]/);
  });

  it('the chip hides a drop exactly as before, by its turn against the strength', () => {
    expect(count(chip, 'if (Drop.w >= Box.w)')).toBe(1);
    expect(chip).not.toMatch(/UpTo|TurnSlack|MadeTo/);
    // (the strength the chip is given is the battle's own, not what the meshes were made for)
    expect(fall).not.toMatch(/Box\[3\] = static_cast<float>\((MadeTo|UpTo)/);
  });

  it('the engine\'s half makes the meshes for the battle\'s strength, and whole if it later rises', () => {
    expect(engineMake).toContain('const double UpTo = bWhole ? 1.0 : Strength;');
    expect(engineMake).toMatch(/WeatherFall::Make\(Layer, Step, Recipe\.MostDrops, Seed \* [^;]*static_cast<uint64>\(Kind\), UpTo\);/);
    expect(inOrder(engineMake, ['MadeTo = 0.0;', 'const double UpTo = bWhole ? 1.0 : Strength;', 'Shown.Drops = Drops.Whole;', 'Shown.Held = Drops.DropCount;',
      'MadeTo = Layers.Num() > 0 ? (UpTo < 1.0 ? UpTo : 1.0) : 0.0;'])).toBe(true);
    // (a rise past what the meshes hold: made again once, whole, so never a third time)
    expect(setFall).toMatch(/Strength = FMath::Clamp\(InStrength, 0\.0, 1\.0\);\s*if \(bReady && Kind != WeatherFall::Kind::None && Made != Kind\)\s*\{\s*Make\(\);\s*\}\s*else if \(bReady && Kind != WeatherFall::Kind::None && Strength > MadeTo\)\s*\{[^}]*bWhole = true;\s*Make\(\);\s*\}/);
    expect(between(fall, 'void FWeatherFall::Clear()', 'FString FWeatherFall::Said() const')).toContain('MadeTo = 0.0;');
    expect(fallHead).toContain('void SetWhole(bool bOn) { bWhole = bOn; }');
    expect(fallHead).toContain('double MadeTo = 0.0;');
    expect(fallHead).toContain('bool bWhole = false;');
    // (said in the log, for the Mac's check)
    expect(fall).toContain('the meshes hold %d of %d drops (made for a strength up to %.2f%s)');
  });

  it('the land battle has a word that makes them whole, set before the strength, and no row or switch', () => {
    expect(inOrder(makeFall, ['Fall->Setup(Root, UnitsPerMetre, Seed)', 'Fall->SetWhole(FParse::Param(FCommandLine::Get(), TEXT("TheaterLandFallWhole")));', 'Fall->SetFall(W.Kind, W.Strength);'])).toBe(true);
    expect(count(land, 'Fall->SetFall(')).toBe(1);
    expect(read('Release2Ship.cpp')).not.toMatch(/FallWhole|falldrops/);
    expect(read('Campaign/TheaterSpeed.cpp')).not.toMatch(/FallWhole/);
    expect(fall + fallHead + core + coreHead + land).not.toMatch(/tc\.Speed\.Fall/);
  });

  it('the cloud test holds the cut against the whole mesh and against the chip\'s own test', () => {
    expect(proof).toContain('TestUpToAll(R);');
    expect(proof).toMatch(/WeatherFall::Make\(L, Step, R\.MostDrops, Seed, S\)/);
    expect(proof).toContain('AsHalf');
  });
});
