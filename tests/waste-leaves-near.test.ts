// tc.Speed.LeavesNear (the 3D game's land battles; waste, 26 December 2026). A metre of a beet row is 21 folded leaves on
// stalks: 471 triangles, drawn whole to 46 m, 4.6 million of them all round a man in a beet field, the heaviest clutter
// counted. With the switch on, a row keeps its folded leaves only in the carpet's squares within 20 m of the eye; past
// them each leaf is one flat sheet with the same outline and no stalk, 192 triangles (Battle/LandLeavesNear.h). What is
// drawn is meant to look the same; the proof of the mechanics is Tools/land_leaves_near/run.sh (which kinds are taken,
// the flat form, a carpet with the line walked beside one without it) and the pictures drawn both ways (Tools/land_field's
// LAND_FIELD_LEAVES_NEAR).
//
// Here stands what that rests on in the sources: off as it comes and no row; with it off nothing is made and nothing
// asked; the beet goes the way the paddy's rice goes (tests/waste-blades-near.test.ts): a lean mesh of its own, today's
// mesh as its twin, a line in the carpet, a turn between 1 and 2 that moves the line and marks the squares; and neither
// switch acts on the other's plants.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { existsSync, readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand';
const read = (name: string): string => readFileSync(`${root}/Source/TheaterCommand/${name}`, 'utf8');
const near = read('Battle/LandLeavesNear.h');
const nearSwitch = read('Battle/LandLeavesNear.cpp');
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
const turn = layClutter.slice(layClutter.indexOf('if (LeavesNearKinds.Num() > 0)'));

describe("a beet field's folded leaves only near the eye", () => {
  it('its switch is off as it comes, in a file of its own, with three values and no row on the ship list', () => {
    expect(nearSwitch).toMatch(/CVarLeavesNear\(\s*TEXT\("tc\.Speed\.LeavesNear"\), 0,/);
    expect(nearSwitch).toContain('return Value <= 0 ? 0 : Value >= 2 ? 2 : 1;');
    expect(read('Campaign/TheaterSpeed.cpp')).not.toContain('LeavesNear');
    expect(read('Release2Ship.cpp')).not.toContain('LeavesNear');
    // (what is leafy and what is flat knows no engine: the cloud test builds it with the field alone)
    expect(near).not.toMatch(/#include "(?!Battle\/LandField\.h")[^"]*"/);
    expect(near).not.toMatch(/\b(TArray|FString|UE_LOG|int32|TEXT\()/);
    expect(near).toContain('constexpr double To = 20.0;');
    expect(existsSync(`${root}/Tools/land_leaves_near/run.sh`)).toBe(true);
  });

  it('with the switch off nothing is made and nothing is asked for the whole battle', () => {
    expect(count(battle, 'LandLeavesNear::Asked()')).toBe(2);
    expect(inOrder(layThings, ['LeavesNearKinds.Reset();', 'LeavesNearAsked = LandLeavesNear::Asked();', 'UStaticMesh* LeanMesh = nullptr;'])).toBe(true);
    // (the plants are looked at only behind the switch, and the kinds listed only where a lean mesh was made)
    expect(layThings).toContain('const bool bFlatLeaves = LeavesNearAsked != 0 && bClutter && !bStalks && Base != LandField::Base::Wheat && LandLeavesNear::Leafy(Shape);');
    expect(count(battle, 'LandLeavesNear::Leafy(')).toBe(1);
    expect(count(battle, 'LandLeavesNear::Lean(')).toBe(1);
    expect(count(battle, 'LeavesNearKinds.AddUnique(Kind);')).toBe(1);
    expect(layThings).toMatch(/if \(LeanMesh\)\s*\{\s*LeanAt = ThingMeshes\.Add\(LeanMesh\);\s*\+\+Meshes;\s*if \(bFlatLeaves\)\s*\{\s*LeavesNearKinds\.AddUnique\(Kind\);/);
    expect(layThings).toMatch(/if \(LeavesNearAsked != 0\)\s*\{\s*UE_LOG/);
    // (a frame's part: nothing but one look at an empty list)
    expect(turn).toMatch(/^if \(LeavesNearKinds\.Num\(\) > 0\)\s*\{\s*const int32 LeavesNow = LandLeavesNear::Asked\(\) == 1 \? 1 : 2;/);
    expect(battleHead).toContain('TArray<int32> LeavesNearKinds;');
    expect(battleHead).toContain('int32 LeavesNearAsked = 0, LeavesWholeTris = 0, LeavesLeanTris = 0;');
  });

  it("the beet goes the rice's way: its own mesh the lean one, today's mesh its twin, a line of its own in the carpet", () => {
    // (never the corn, so the lean mesh is always its own and the twin casts no shadow, as the beet casts none today)
    expect(layThings).toContain('UStaticMesh* OwnMesh = LeanMesh && (!bCornLean || BladesNearAsked == 1) ? LeanMesh : Mesh;');
    expect(layThings).toContain('if (bCornTwin || LeanMesh)');
    expect(layThings).toContain('Shadowed->SetCastShadow(bCornTwin);');
    expect(layThings).toMatch(/for \(const int32 Kind : LeavesNearKinds\)\s*\{\s*Carpet->ShadowTo\[static_cast<size_t>\(Kind\)\] = LeavesNearAsked == 1 \? LandLeavesNear::To : 1\.0e9;\s*\}/);
    // (neither switch lists the other's kinds: the beet's branch stands before the corn's and the rice's)
    expect(inOrder(layThings, ['if (bFlatLeaves)', 'LeavesNearKinds.AddUnique(Kind);', 'else if (bCornLean)', 'BladesNearKinds.AddUnique(Kind);'])).toBe(true);
  });

  it('turned between 1 and 2 the line moves and the squares held are marked, and the log says what is laid where', () => {
    expect(turn).toMatch(/if \(LeavesNow != LeavesNearAsked\)\s*\{\s*for \(const int32 Kind : LeavesNearKinds\)\s*\{\s*Carpet->ShadowTo\[static_cast<size_t>\(Kind\)\] = LeavesNow == 1 \? LandLeavesNear::To : 1\.0e9;\s*\}\s*Carpet->Mark\(EyeAt\.X, EyeAt\.Y, 96\.0\);\s*Carpet->Mark\(LookAt\.X, LookAt\.Y, 48\.0\);/);
    expect(turn).toContain('LeavesNearAsked = LeavesNow;');
    expect(turn).toContain('%d rows laid whole and %d lean, %d triangles for the %d they were');
    // (the log's count of each mesh: the lean one is the kind's own, the whole one its twin)
    expect(inOrder(turn, ['Lean += Carpet->Count(Own);', 'Whole += ClutterTwin.IsValidIndex(Own) && ClutterTwin[Own] >= 0 ? Carpet->Count(ClutterTwin[Own]) : 0;'])).toBe(true);
  });
});
