// tc.Speed.PlainMen (the 3D game's land battles; waste, 25 December 2026). A dressed man's farthest size is 595 to 784
// triangles on 465 to 694 points and he wears it from 50 of the window's lines tall down to nothing: from the general's
// height hundreds of men stand 4 to 10 lines tall, every point of each bent on the chip by two bones. With the switch on,
// a plainer body is made of that size as a set of men is first dressed (Battle/LandClothPlain.h: 0.63 of the points, 0.83
// of the triangles, no soldier file changed) and worn by the far men under 26 lines tall. What is drawn is meant to be the
// same; the proof of that is Tools/land_cloth_plain/run.sh (the game's own LandMen and LandClothPlain: 60,480 pictures of
// both bodies in fourteen poses from sixteen sides at five heights, no dot well inside a man left open).
//
// Here stands what that rests on in the sources: the switch is off as it comes and has no row; with it off nothing is
// made, no man is looked up twice and the log's line is the same to the letter; with it on the body is a size past the
// last, with and without a shadow as the farthest size is, made from the farthest level's own ink; who wears it is decided
// where the size is chosen, with the size's own line untouched; the switch is asked where the sets are made and once a
// frame, never for a man; a gore twin's men never get one; and the gun's points are never joined.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { existsSync, readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand';
const read = (name: string): string => readFileSync(`${root}/Source/TheaterCommand/${name}`, 'utf8');
const plain = read('Battle/LandClothPlain.h');
const plainSwitch = read('Battle/LandClothPlain.cpp');
const cloth = read('Battle/LandCloth.cpp');
const clothHead = read('Battle/LandCloth.h');
const between = (text: string, from: string, to: string): string => {
  const a = text.indexOf(from);
  expect(a, from).toBeGreaterThan(-1);
  const b = text.indexOf(to, a + from.length);
  expect(b, to).toBeGreaterThan(a);
  return text.slice(a, b);
};
const grow = between(cloth, 'bool FLandCloth::Grow(', 'bool FLandCloth::MakeSet(');
const makeSet = between(cloth, 'bool FLandCloth::MakeSet(', 'bool FLandCloth::MakeHat(');
const place = between(cloth, 'bool FLandCloth::Place(', 'void FLandCloth::Put(');
const send = between(cloth, 'void FLandCloth::Send()', 'FString FLandCloth::Told()');
const told = cloth.slice(cloth.indexOf('FString FLandCloth::Told()'));
/** Where each of some words first stands in a text, each of them there, and in this order. */
const inOrder = (text: string, words: string[]): boolean => {
  const at = words.map((word) => {
    const found = text.indexOf(word);
    expect(found, word).toBeGreaterThanOrEqual(0);
    return found;
  });
  return at.every((each, k) => k === 0 || at[k - 1] < each);
};

describe('the far dressed men\'s plainer body', () => {
  it('its switch is off as it comes, in a file of its own, with three values and no row on the ship list', () => {
    expect(plainSwitch).toMatch(/CVarPlainMen\(\s*TEXT\("tc\.Speed\.PlainMen"\), 0,/);
    expect(plainSwitch).toContain('return Value <= 0 ? 0 : Value >= 2 ? 2 : 1;');
    expect(read('Campaign/TheaterSpeed.cpp')).not.toContain('PlainMen');
    expect(read('Release2Ship.cpp')).not.toContain('PlainMen');
    // (the body's maker knows no engine: the cloud test builds it with LandMen alone)
    expect(plain).not.toMatch(/#include "(?!Battle\/LandMen\.h")[^"]*"/);
    expect(plain).not.toMatch(/\b(TArray|FString|UE_LOG|int32|TEXT\()/);
  });

  it('with the switch off nothing is made, no man is looked up twice and the log is the same to the letter', () => {
    // (the body, its mesh, its two parts and its lines in the log all stand under the one question)
    const made = between(makeSet, 'if (PlainNow > 0)\n\t{', '\n\treturn true;\n}');
    for (const word of ['LandClothPlain::Make(', 'ClothMesh(', 'AddPart(', 'UE_LOG(']) {
      expect(makeSet.split(word).length - 1, word).toBeGreaterThan(0);
    }
    expect(made.split('LandClothPlain::Make(').length - 1).toBe(1);
    expect(makeSet.split('LandClothPlain::').length - 1).toBe(made.split('LandClothPlain::').length - 1);
    expect(makeSet.split('Sizes, ').length - 1).toBe(made.split('Sizes, ').length - 1);
    // (who wears it: never with the switch at 0 or at 2, never before a body was made; then the size's own part, as before)
    expect(place).toContain('M.bPlain = PlainNow == 1 && PlainSets > 0 && Level == Farthest && LandClothPlain::Past(Pixels, M.bPlain);');
    expect(place).toContain('const int32* Part = M.bPlain ? PartOf.Find(PartId(Set, Body, 0, Sizes, bDark)) : nullptr;');
    expect(place).toMatch(/else\s*\{\s*M\.bPlain = false;\s*Part = PartOf\.Find\(PartId\(Set, Body, 0, Level, bDark\)\);\s*\}/);
    // (the log: the growth's line only with the switch on, the men's line longer only then)
    expect(grow).toMatch(/if \(PlainNow > 0 && SetsMade > SetsBefore\)\s*\{\s*UE_LOG\(/);
    expect(told).toContain('TEXT("dressed men a frame, near to far: %.0f, %.0f, %.0f, %.0f; bones sent for %.0f lines in %.0f runs")');
    expect(told).toMatch(/if \(PlainNow > 0 \|\| ToldPlain > 0\)\s*\{\s*Said \+= FString::Printf\(TEXT\("; of the farthest %\.0f a frame in the plainer body \(tc\.Speed\.PlainMen %d\)"\), ToldPlain \/ Frames, PlainNow\);\s*\}/);
  });

  it('is a size past the last, of the farthest level and its ink, with and without a shadow as the farthest is', () => {
    expect(makeSet).toContain('UMaterialInstanceDynamic* FarPartInk = InkFor(*Cloth, Farthest);');
    expect(makeSet).toMatch(/LandClothPlain::Make\(\*Cloth, Cloth->Body\[Farthest\], Plainer, &Made\)\s*\? ClothMesh\(Owner\.Get\(\), Men, Set, Plainer, true, bThrown, FarPartInk, U, nullptr\) : nullptr;/);
    expect(inOrder(makeSet, ['Keep->Add(PlainMesh);', 'PartOf.Add(PartId(Set, Body, 0, Sizes, true), AddPart(PlainMesh, FarPartInk, true, true));',
      'PartOf.Add(PartId(Set, Body, 0, Sizes, false), AddPart(PlainMesh, FarPartInk, false, true));', '++PlainSets;'])).toBe(true);
    // (the farthest level's own two parts, untouched)
    expect(makeSet).toMatch(/PartOf\.Add\(PartId\(Set, Body, 0, Level, true\), AddPart\(Mesh, PartInk, true, true\)\);\s*if \(bFar\)\s*\{\s*PartOf\.Add\(PartId\(Set, Body, 0, Level, false\), AddPart\(Mesh, PartInk, false, true\)\);/);
    // (a part's number has room for it: a level's two halves in eight bits)
    expect(clothHead).toContain('static_cast<int64>(Level * 2 + (bShade ? 1 : 0))');
  });

  it('who wears it is decided where the size is chosen, and nothing else of him changes', () => {
    expect(inOrder(place, ['const int32 Level = LandClothPack::LevelOf(Pixels, M.Level, DrawnShare);', 'const bool bDark = Level < Farthest || bShade;',
      'M.bPlain = PlainNow == 1', 'M.Level = Level;', '++ToldAt[Level];', 'Put(Man, Body, *Part, At, bNumbers);'])).toBe(true);
    // (his level, his head and his helmet go by the size as before: the plainer body is asked for once, for his body)
    expect(place.split('Sizes').length - 1).toBe(1);
    expect(place).toContain('PartOf.Find(PartId(HeadSet, Hat, Who.Finish, Level, bDark))');
    expect(clothHead).toMatch(/int32 Level = -1;\s*uint32 Seen = 0;\s*\/\*\*[^\n]*\*\/\s*bool bPlain = false;/);
    // (the mark, and the levels' own give either way)
    expect(plain).toContain('constexpr double Mark = 26.0;');
    expect(plain).toContain('inline bool Past(double Pixels, bool bNow) { return Pixels < Mark * (bNow ? 1.05 : 0.95); }');
  });

  it('asks the switch where the sets are made and once a frame after the men are placed, never for a man', () => {
    expect(cloth.split('LandClothPlain::Asked()').length - 1).toBe(2);
    expect(inOrder(grow, ['PlainNow = LandClothPlain::Asked();', 'for (; SetsMade < Men.ClothSets(); ++SetsMade)'])).toBe(true);
    expect(inOrder(send, ['SendBones();', '++ToldFrames;', 'PlainNow = LandClothPlain::Asked();'])).toBe(true);
    expect(place).not.toContain('Asked()');
    expect(clothHead).toMatch(/int32 PlainNow = 0, PlainSets = 0;\s*int64 ToldPlain = 0;/);
  });

  it('leaves a gore twin\'s men, the gun and the thin things as they are', () => {
    expect(plain).toMatch(/if \(!File\.Limbs\.empty\(\)\)\s*\{\s*return false;\s*\}/);
    // (the gun's points keep their own cells; the helmet and cap the finer ones)
    expect(plain).toContain('File.Gun');
    expect(plain).toMatch(/File\.OwnHelmet \| File\.Bare/);
    expect(plain).toContain('constexpr float Cell = 0.12f, FineCell = 0.06f, Fuller = 0.012f, AreaKept = 0.8f, ShortFacing = 0.5f;');
  });

  it('has its cloud test beside it', () => {
    expect(existsSync(`${root}/Tools/land_cloth_plain/run.sh`)).toBe(true);
    const test = readFileSync(`${root}/Tools/land_cloth_plain/land_cloth_plain_test.cpp`, 'utf8');
    for (const pose of ['fire_kneel', 'fire_prone', 'crawl', 'die_back', 'die_forward']) {
      expect(test, pose).toContain(`"${pose}"`);
    }
    expect(test).toContain('#include "Battle/LandClothPlain.h"');
  });
});
