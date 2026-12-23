// tc.Speed.HalfSmoke (the 3D game's land battles): everything see-through, which is the effects kit's one mesh (smoke,
// dust, fire, flashes, tracers), drawn at half the picture's size each way. On the hot Mac of 23 December 2026 the
// graphics chip's time followed the smoke on screen. It changes the picture a little, so it ships OFF until Brian has
// seen the pairs from his Mac; held here: off by default, laid and lifted by the lean frame's own careful lay and lift,
// and nothing changed for a battle that has the switch off.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const source = 'unreal/TheaterCommand/Source/TheaterCommand';
const speed = readFileSync(`${source}/Campaign/TheaterSpeed.cpp`, 'utf8');
const between = (text: string, from: string, to: string): string => {
  const a = text.indexOf(from);
  expect(a).toBeGreaterThan(-1);
  const b = text.indexOf(to, a);
  expect(b).toBeGreaterThan(a);
  return text.slice(a, b);
};
const lay = between(speed, 'void LayLeanLand(bool bBattleLight)', 'static bool LeanGroupLaidAgain(');
const lift = between(speed, 'void LiftLeanLand()', 'static void SayLeanLand(');

describe('smoke at half size in land battles', () => {
  it('is off unless asked for, and is the engine\'s see-through buffer at half size', () => {
    expect(speed).toMatch(/CVarHalfSmoke\(\s*TEXT\("tc\.Speed\.HalfSmoke"\), 0,/);
    expect(speed).toMatch(/CVarHalfSmokeSet\(\s*TEXT\("tc\.Speed\.HalfSmokeSet"\),\s*TEXT\("r\.SeparateTranslucencyScreenPercentage:50"\),/);
    const ship = readFileSync(`${source}/Release2Ship.cpp`, 'utf8');
    expect(ship).toMatch(/\{ TEXT\("halfsmoke"\), EKind::Variable, TEXT\("[^"]+"\), TEXT\(""\), TEXT\("tc\.Speed\.HalfSmoke"\), false, /);
  });

  it('leaves a battle without the switch as it was: nothing laid with neither switch, the lean set only in the battle\'s light', () => {
    expect(lay).toContain('if (!bLean && !bHalfSmoke)\n\t\t{\n\t\t\treturn;\n\t\t}');
    expect(lay).toContain('const bool bLeanLaid = bLean && bBattleLight;');
    expect(lay).toContain('if (!bLeanLaid && !bHalfSmoke)\n\t\t{\n\t\t\treturn;\n\t\t}');
    expect(lay).toContain('if (bLeanLaid)\n\t\t{\n\t\t\tCVarLeanLandSet.GetValueOnGameThread().ParseIntoArray(Each, TEXT(";"), true);\n\t\t}');
    // (and the log names the lean switch alone then, letter for letter as before)
    expect(lay).toContain('LeanOf = bLeanLaid && bHalfSmoke ? TEXT("tc.Speed.LeanLand, tc.Speed.HalfSmoke") : bHalfSmoke ? TEXT("tc.Speed.HalfSmoke") : TEXT("tc.Speed.LeanLand");');
  });

  it('lays the smoke\'s settings after the lean ones, whatever the battle\'s light, each at the rank it already has', () => {
    const smoke = between(lay, 'if (bHalfSmoke)', 'LeanOf = ');
    expect(smoke).toContain('CVarHalfSmokeSet.GetValueOnGameThread().ParseIntoArray(Smoke, TEXT(";"), true);');
    expect(smoke).toContain('Each.Append(Smoke);');
    expect(smoke).not.toContain('bBattleLight');
    expect(lay.indexOf('const int32 LeanCount = Each.Num();')).toBeLessThan(lay.indexOf('if (bHalfSmoke)'));
    // (one loop lays both sets: never over a hand's or -TheaterSet's value, never at a higher rank than it has)
    expect(lay.match(/for \(int32 Index = 0; Index < Each\.Num\(\); \+\+Index\)/g)).toHaveLength(1);
    expect(lay).toContain('if (RankNow > static_cast<uint32>(ECVF_SetByCode))');
    expect(lay).toContain('Kept.By = static_cast<EConsoleVariableFlags>(FMath::Max(RankNow, static_cast<uint32>(ECVF_SetByScalability)));');
    expect(lay.match(/LeanKept\.Add\(/g)).toHaveLength(1);
  });

  it('puts them back as the battle ends by the one lift, which a new lay calls first', () => {
    expect(lay.indexOf('LiftLeanLand();')).toBeLessThan(lay.indexOf('CVarHalfSmoke.GetValueOnGameThread()'));
    expect(lift).toContain('for (int32 Index = LeanKept.Num() - 1; Index >= 0; --Index)');
    expect(lift).toContain('LeanKept.Reset();');
    const land = readFileSync(`${source}/Battle/LandBattle.cpp`, 'utf8');
    expect(land.match(/TheaterSpeed::LayLeanLand\(/g)).toHaveLength(1);
    expect(land.match(/TheaterSpeed::LiftLeanLand\(\);/g)).toHaveLength(1);
  });
});
