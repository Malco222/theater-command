// tc.Speed.PlainSea (the 3D game's battles over water): the sea painted without the parts of its paint that never show where it
// is. It ships OFF until the Mac has timed it. That the picture is the same is Tools/plain_sea's to say, which works the paints out
// side by side and lays the game's own sea on stand-ins; held here is what that test stands on, and the rule for whoever changes
// the sea next.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const project = 'unreal/TheaterCommand';
const read = (file: string): string => readFileSync(`${project}/Source/TheaterCommand/${file}`, 'utf8');
const speed = read('Campaign/TheaterSpeed.cpp');
const stage = read('Battle/AirStage.cpp');
const air = read('Battle/AirBattle.cpp');
const plain = read('Battle/PlainSea.h');
const content = readFileSync(`${project}/Tools/build_content.py`, 'utf8');
/** From a text's first words to the first line after them that closes a function. */
const body = (text: string, from: string): string => {
  const a = text.indexOf(from);
  expect(a, from).toBeGreaterThan(-1);
  return text.slice(a, text.indexOf('\n}\n', a));
};
/** Each function of a source, whole. */
const functions = (text: string): string[] => text.match(/^[A-Za-z][^\n;]*\)(?: const)?\n\{\n[\s\S]*?^\}$/gm) ?? [];

describe("a battle's sea without the paint that never shows", () => {
  it('is off unless asked for, with no row on the ship list until the Mac has timed it', () => {
    expect(speed).toMatch(/CVarPlainSea\(\s*TEXT\("tc\.Speed\.PlainSea"\), 0,/);
    expect(read('Release2Ship.cpp')).not.toContain('PlainSea');
  });

  it('names the forms that build_content.py makes, each out of the same sea with the same parts left out', () => {
    const forms = [...plain.slice(plain.indexOf('inline Form FormOf')).matchAll(/Form\{ "(\w+)", (?:"(\w+)"|nullptr) \}/g)].flatMap((m) => [m[1], m[2]]).filter(Boolean);
    expect(forms.sort()).toEqual(['M_PlainSeaAir', 'M_PlainSeaAirFar', 'M_PlainSeaAirOpen', 'M_PlainSeaAirOpenFar', 'M_PlainSeaFleet']);
    const loop = content.split('\n').find((line: string) => line.startsWith('for name, build in (("M_MapSurface"')) ?? '';
    expect(loop).toContain('("M_StageSea", build_stage_sea)');
    for (const form of forms) {
      // (sky: what it mirrors, a fleet action's alone; shored: a shore's picture over it; caps: the whitecaps)
      const left = [form.startsWith('M_PlainSeaAir') && 'sky=False', !/^M_PlainSeaAir(Far)?$/.test(form) && 'shored=False', form.endsWith('Far') && 'caps=False'].filter(Boolean).join(', ');
      expect(loop, form).toContain(`("${form}", lambda: build_stage_sea("${form}", ${left}))`);
    }
    expect(content).toContain('def build_stage_sea(name="M_StageSea", sky=True, shored=True, caps=True):');
  });

  it('is told of every number the sea is given, whoever gives it', () => {
    const givers = functions(stage).filter((text) => /\bSeaInk->Set\w+ParameterValue\(/.test(text));
    expect(givers.length).toBeGreaterThanOrEqual(4);
    for (const text of givers) {
      const told = text.indexOf('bSeaInkTold = true;');
      expect(told, text.split('\n')[0]).toBeGreaterThan(-1);
      expect(told, text.split('\n')[0]).toBeLessThan(text.search(/\bSeaInk->Set\w+ParameterValue\(/));
    }
    // (the ones that make the ink lay the sea after, which tells of it too; a fleet action's says it mirrors the sky before)
    const lay = body(stage, 'void AAirStage::BuildSea()');
    expect(lay).toContain('bSeaInkTold = true;');
    const raise = stage.slice(stage.indexOf('Moving->SetScalarParameterValue(TEXT("SkyReflect")'));
    expect(raise.slice(raise.indexOf('BuildSea();')).split('\n}\n')[0]).not.toMatch(/Moving->Set/);
    // and nothing outside the stage reaches the sea's ink
    expect(read('Battle/AirStage.h')).toMatch(/private:[\s\S]*TObjectPtr<UMaterialInstanceDynamic> SeaInk;/);
  });

  it('asks which water is far when nothing moves the eye any more in that picture', () => {
    const tick = body(air, 'void AAirBattle::Tick(float DeltaSeconds)');
    const after = tick.slice(tick.lastIndexOf('TakeShots(Real);'));
    expect(after).toContain('Stage->SeaSeenFrom(Eye->GetActorLocation(), Eye->GetCameraComponent()->FieldOfView,');
    expect(after.replace(/\/\/.*$/gm, '')).not.toMatch(/Eye->Set|SetFieldOfView|SetActorLocation/);
  });

  it('lays the sea in one sheet, as it was, unless an air battle opens with the switch at 2', () => {
    const lay = body(stage, 'void AAirStage::BuildSea()').replace(/\s+/g, ' ');
    expect(lay).toMatch(/bSeaInBlocks = TheaterSpeed::PlainSea\(\) >= 2 && SeaMoves\(\) && !SeaMirrors\(\); SeaMiddle = Middle; if \(!bSeaInBlocks\) \{ Laid\(PlainSea::Piece\(\)\); return; \}/);
    expect(body(stage, 'void AAirStage::DressSea()').replace(/\s+/g, ' ')).toMatch(/if \(\(Plain <= 0 && SeaPlainNow <= 0\) \|\| !SeaInk\) \{ return;/);
  });
});
