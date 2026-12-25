// tc.Speed.StillLeaves (the 3D game's land battles): what the wind bends left out of the picture's map of movement.
// A material that moves its own points has its mesh drawn into that map every frame, standing or not: every tree, hedge
// and blade of grass a second time, with each point worked out for this frame and the last (on the Mac, 24 December
// 2026, the field's standing things were 1.3 of that pass's 1.9 ms in Vinnitsa's general's view). Told not to, the same
// copies are drawn in the plain depth pass, and the smoothing between frames takes a swaying leaf for a still one. That
// may show on the nearest leaves, so the switch ships OFF until the Mac has timed and pictured it. Held here: off by
// default and not on the ship list; every copy the wind bends is told before it enters the field, the grass apart from
// the trees; a turn of the switch makes again the proxies it changes and no others; men and vehicles, which move by
// the same means and need the map, are never told; and Unreal's switch is reached by its name, so that the game still
// builds on an engine without it.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readdirSync, readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const source = 'unreal/TheaterCommand/Source/TheaterCommand';
const speed = readFileSync(`${source}/Campaign/TheaterSpeed.cpp`, 'utf8');
const head = readFileSync(`${source}/Campaign/TheaterSpeed.h`, 'utf8');
const battle = readFileSync(`${source}/Battle/LandBattle.cpp`, 'utf8');
const between = (text: string, from: string, to: string): string => {
  const a = text.indexOf(from);
  expect(a).toBeGreaterThan(-1);
  const b = text.indexOf(to, a);
  expect(b).toBeGreaterThan(a);
  return text.slice(a, b);
};
const everySource = (): [string, string][] =>
  ['Battle', 'Campaign', 'Effects', 'Look'].flatMap((folder) => {
    let names: string[] = [];
    try {
      names = readdirSync(`${source}/${folder}`);
    } catch {
      return [];
    }
    return names
      .filter((f: string) => f.endsWith('.cpp') || f.endsWith('.h'))
      .map((f: string): [string, string] => [`${folder}/${f}`, readFileSync(`${source}/${folder}/${f}`, 'utf8')]);
  });
const windblown = between(battle, 'const auto Windblown = [this, SwayTo, U]', '\n\t};\n');
const tell = between(battle, 'bool ALandBattle::TellWindMotion(', 'void ALandBattle::TurnStillLeaves()');
const turn = between(battle, 'void ALandBattle::TurnStillLeaves()', 'void ALandBattle::TrimSky()');

describe('what the wind bends left out of the picture\'s map of movement', () => {
  it('is off unless asked for, with no row on the ship list until the Mac has timed and pictured it', () => {
    expect(speed).toMatch(/CVarStillLeaves\(\s*TEXT\("tc\.Speed\.StillLeaves"\), 0,/);
    expect(speed).toMatch(/int32 StillLeaves\(\)\s*\{\s*return CVarStillLeaves\.GetValueOnGameThread\(\) & 3;\s*\}/);
    expect(head).toContain('tc.Speed.StillLeaves  0 (default)');
    expect(head).toContain('TO BE LOOKED AT on the Mac before anybody is given it');
    expect(readFileSync(`${source}/Release2Ship.cpp`, 'utf8')).not.toContain('tc.Speed.StillLeaves');
  });

  it('tells every copy the wind bends before it enters the field, the grass apart from what stands on it', () => {
    // (with the wind off nothing sways and nothing is told: that way out comes first)
    const windOff = windblown.indexOf('Copies->SetEvaluateWorldPositionOffset(false);');
    const kept = windblown.indexOf('(bClutterCopy ? SwayingClutter : SwayingThings).Add(Copies);');
    const told = windblown.indexOf('TellWindMotion(Copies, (LeavesStill & (bClutterCopy ? 1 : 2)) == 0);');
    expect(windOff).toBeGreaterThan(0);
    expect(windblown.slice(windOff, kept)).toMatch(/^[^\n]*\n\s*return;\s*\}/);
    expect(kept).toBeGreaterThan(windOff);
    expect(told).toBeGreaterThan(kept);
    // (a slab of thick grass or corn, row thickgrass, is told with the grass, before the ways out above)
    const slab = windblown.slice(windblown.indexOf('if (bSlab)'), windblown.indexOf('if (!bSways)'));
    expect(slab).toMatch(/SwayingClutter\.Add\(Copies\);\s*TellWindMotion\(Copies, \(LeavesStill & 1\) == 0\);\s*return;/);
    // (the same word says how far it sways: a clutter copy to 120 m, a standing thing to SwayTo)
    expect(windblown).toContain('(bClutterCopy ? FMath::Min(SwayTo, 120.0f) : SwayTo)');
    // (its three users, each before the copy is registered: no proxy is made twice as the field is laid)
    // (bSlab: the grass slabs; hay is cut from the same picture, but lies still, so it goes with the things)
    expect(battle).toContain('const bool bOfHay = Shape.bGrass && Base == LandField::Base::Haycock, bSlab = Shape.bGrass && !bOfHay;');
    const calls = [...battle.matchAll(/\bWindblown\((\w+), bSways, (\w+), bSlab\);/g)];
    expect(calls.map((c) => `${c[1]} ${c[2]}`)).toEqual(['Copies bClutter', 'Shadowed true', 'Own false']);
    for (const call of calls) {
      const made = battle.lastIndexOf('NewObject<', call.index!);
      expect(made).toBeGreaterThan(0);
      expect(battle.slice(made, call.index!)).not.toContain('RegisterComponent(');
      const registered = battle.indexOf(`${call[1]}->RegisterComponent();`, call.index!);
      expect(registered).toBeGreaterThan(call.index!);
      expect(registered - call.index!).toBeLessThan(2500);
    }
    // (the switch is read once, before the first of them, and the lists begin empty)
    const lay = between(battle, 'FParse::Value(FCommandLine::Get(), TEXT("TheaterLandSwayTo="), SwayTo);', 'const auto Windblown = [this, SwayTo, U]');
    expect(lay).toContain('SwayingClutter.Reset();');
    expect(lay).toContain('SwayingThings.Reset();');
    expect(lay).toContain('LeavesStill = TheaterSpeed::StillLeaves();');
  });

  it('makes again, when the switch turns, the proxies of the copies it changes and no others', () => {
    expect(turn).toMatch(/const int32 Now = TheaterSpeed::StillLeaves\(\);\s*if \(Now == LeavesStill\)\s*\{\s*return;\s*\}\s*LeavesStill = Now;/);
    expect(turn).toMatch(/if \(Copies && TellWindMotion\(Copies, bWrites\)\)\s*\{\s*Copies->MarkRenderStateDirty\(\);/);
    expect(turn.match(/MarkRenderStateDirty\(\)/g)).toHaveLength(1);
    expect(turn).toContain('Tell(SwayingClutter, (Now & 1) == 0);');
    expect(turn).toContain('Tell(SwayingThings, (Now & 2) == 0);');
    // (nothing is moved, hidden or given new places here: the woods' kept shadows stand, tests/speed-keep-shade)
    expect(turn).not.toMatch(/UpdateInstanceTransform|SetVisibility|SetHiddenInGame|AddInstance|RemoveInstance/);
    // (asked once a frame, when the eye stands as the picture will be taken; and while the world is paused, when no
    // actor ticks, from the engine's ticker, so that a measurement's held view is timed and pictured as the switch says)
    expect(battle.match(/\bTurnStillLeaves\(\);/g)).toHaveLength(2);
    expect(battle).toMatch(/TrimSky\(\); \/\/ [^\n]*\n\tTurnStillLeaves\(\);/);
    expect(battle).toMatch(/if \(!bLeavesTicker\)\s*\{\s*bLeavesTicker = true;\s*FTSTicker::GetCoreTicker\(\)\.AddTicker\(FTickerDelegate::CreateWeakLambda\(this, \[this\]\(float\)\s*\{\s*if \(const UWorld\* HeldWorld = GetWorld\(\); HeldWorld && HeldWorld->IsPaused\(\)\)\s*\{\s*TurnStillLeaves\(\);\s*\}\s*return true;/);
  });

  it('says true only when it changed something, and builds on an engine without Unreal\'s switch', () => {
    expect(tell).toContain('FindFProperty<FBoolProperty>(UStaticMeshComponent::StaticClass(), FName(TEXT("bWorldPositionOffsetWritesVelocity")))');
    expect(tell).toMatch(/if \(!Writes\)\s*\{[\s\S]*?return false;\s*\}/);
    expect(tell).toMatch(/if \(!Mesh \|\| Writes->GetPropertyValue_InContainer\(Mesh\) == bWrites\)\s*\{\s*return false;\s*\}\s*Writes->SetPropertyValue_InContainer\(Mesh, bWrites\);\s*return true;/);
    expect(battle).toContain('#include "UObject/UnrealType.h"');
    // (the member is named in that one place, inside a text: never as a member of a mesh)
    const named = everySource().flatMap(([file, text]) => (text.match(/[^\n]*bWorldPositionOffsetWritesVelocity[^\n]*/g) ?? []).map((line) => `${file}: ${line.trim()}`));
    expect(named.filter((line) => !/TEXT\("[^"]*bWorldPositionOffsetWritesVelocity/.test(line))).toEqual([]);
    // (and once in LandBattleWarm.cpp, which lays a twin's as its kind's is: tests/speed-warm-twins.test.ts)
    expect(named.every((line) => line.startsWith('Battle/LandBattle.cpp: ') || line.startsWith('Battle/LandBattleWarm.cpp: '))).toBe(true);
    expect(named.filter((line) => line.startsWith('Battle/LandBattleWarm.cpp: '))).toHaveLength(1);
  });

  it('never tells the men, the vehicles or anything else that moves by the same means', () => {
    // (they need the map of movement: a running man is not where he was a frame ago)
    const users = everySource().filter(([, text]) => /\bTellWindMotion\(/.test(text)).map(([file]) => file);
    expect(users.sort()).toEqual(['Battle/LandBattle.cpp', 'Battle/LandBattle.h']);
    expect(battle.match(/\bTellWindMotion\(/g)).toHaveLength(4); // (its body, Windblown's two ways, the turn)
    const lists = everySource().flatMap(([file, text]) => (text.match(/\bSwaying(?:Clutter|Things)\b[^;\n]*/g) ?? []).map((use) => `${file}: ${use}`));
    const added = lists.filter((use) => /\.Add\(/.test(use));
    expect(added).toEqual(['Battle/LandBattle.cpp: SwayingClutter.Add(Copies)', 'Battle/LandBattle.cpp: SwayingClutter : SwayingThings).Add(Copies)']);
  });
});
