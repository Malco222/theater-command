// A sea battle's effects drawn on another core while the foam is laid (tc.Speed.SeaAside, 26 December 2026).
// The graphics thread read the Mac's twelve sea logs of 24 December: on a hot Mac the game thread holds a sea battle
// back (15 to 18 ms in 53 windows) where the chip has room. Air and land battles have had the effects kit drawn on a
// worker since November (TickBegin, TickEnd); a sea battle still drew it on the game thread, after its foam. The switch
// is OFF as it comes until the MacBook Air has timed it. Held here, in the source's own words: that it is off, that off
// everything stands where it stood, that nothing but the laying of the marks is done while the worker has the kit, that
// this laying asks nothing of the kit, and that the scene's parts carry names in the speed log.
// @ts-ignore (node's own modules: the test reads the game's sources)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const source = 'unreal/TheaterCommand/Source/TheaterCommand';
const speed: string = readFileSync(`${source}/Campaign/TheaterSpeed.cpp`, 'utf8');
const head: string = readFileSync(`${source}/Campaign/TheaterSpeed.h`, 'utf8');
const ship: string = readFileSync(`${source}/Release2Ship.cpp`, 'utf8');
const sea: string = readFileSync(`${source}/Battle/SeaBattle.cpp`, 'utf8');

/** A function of the scene, from its first line to the brace that closes it at the line's start. */
function body(name: string): string {
  const found = new RegExp(`^[A-Za-z].*ASeaBattle::${name}\\(`, 'm').exec(sea);
  expect(found, name).not.toBeNull();
  const from = found!.index;
  return sea.slice(from, sea.indexOf('\n}', from) + 2);
}

/** The same without what is only said: comments. */
function bare(text: string): string {
  return text.replace(/\/\/[^\n]*/g, '').replace(/\/\*[\s\S]*?\*\//g, '');
}

const tick = bare(body('Tick'));

describe("a sea battle's effects kit on another core (tc.Speed.SeaAside)", () => {
  it('is off as it comes, and no ship list turns it on', () => {
    expect(speed).toMatch(/CVarSeaAside\(\s*TEXT\("tc\.Speed\.SeaAside"\), 0,/);
    expect(speed).toMatch(/bool SeaAside\(\)\s*\{\s*return CVarSeaAside\.GetValueOnGameThread\(\) != 0;\s*\}/);
    expect(head).toContain('bool SeaAside();');
    expect(head).toContain('tc.Speed.SeaAside     0 (default)');
    expect(ship).not.toContain('tc.Speed.SeaAside');
    // (one reader in the whole scene)
    expect(sea.match(/TheaterSpeed::SeaAside\(\)/g)).toHaveLength(1);
  });

  it('off, lays the marks and draws the kit where they always stood', () => {
    const order = ['Stage->Advance(S.BattleT);', 'DrawPlanes();', 'RunTrails();', 'DrawMarks();', 'AimEye();', 'ShipsSea->Draw();', 'TickRealSea();', 'DrawWrecks();'];
    let at = 0;
    for (const step of order) {
      const next = tick.indexOf(step, at);
      expect(next, step).toBeGreaterThan(at);
      at = next;
    }
    expect(tick).toMatch(/if \(bMarksMeanwhile\)\s*\{\s*SeeMenLand\(\);\s*\}\s*else\s*\{\s*THEATER_SPEED_SCOPE\(SeaMarks\);\s*DrawMarks\(\);\s*\}\s*AimEye\(\);/);
    expect(tick).toMatch(/else\s*\{\s*Effects->Tick\(S\.BattleT, Eye->GetActorLocation\(\)/);
    expect(tick.match(/Effects->Tick\(/g)).toHaveLength(1);
    expect(tick.match(/DrawMarks\(\);/g)).toHaveLength(2);
  });

  it('on, does nothing but lay the marks between the two ends, and never leaves the worker running', () => {
    expect(tick).toMatch(/Effects->TickBegin\([^;]*\);\s*\{\s*THEATER_SPEED_SCOPE\(SeaMarks\);\s*DrawMarks\(\);\s*\}\s*Effects->TickEnd\(\);/);
    expect(sea.match(/Effects->TickBegin\(/g)).toHaveLength(1);
    expect(sea.match(/Effects->TickEnd\(/g)).toHaveLength(1);
    // (both ends are given the same words as the whole Tick)
    const words = (call: string) => tick.slice(tick.indexOf(call) + call.length, tick.indexOf(');\n', tick.indexOf(call)));
    expect(words('Effects->TickBegin(')).toBe(words('Effects->Tick('));
  });

  it('stands aside where there is no eye, no kit, or the real water has the foam', () => {
    expect(tick).toContain('const bool bMarksMeanwhile = TheaterSpeed::SeaAside() && Effects && Eye && !(RealSea && RealSea->IsOn());');
    // (the mark is taken once and read twice: a switch turned between the two would lay the foam twice or never)
    expect(tick.match(/bMarksMeanwhile/g)).toHaveLength(3);
  });

  it('asks nothing of the kit while the worker has it, and moves nothing the worker looks at', () => {
    for (const name of ['SeeMenLand', 'DrawMarks', 'LayFoam', 'LayOil', 'GatherWakes', 'DrawMarksPooled', 'PoolMarks']) {
      const text = bare(body(name));
      expect(text, name).not.toMatch(/\bEffects\b/);
      expect(text, name).not.toMatch(/SetActorLocation|SetActorTransform|SetRelativeLocation|SetRelativeTransform|SetWorldLocation|SetWorldTransform/);
      expect(text, name).not.toMatch(/Stage->(Advance|SeaLitBy|SetDay|Build|Show)/);
    }
  });

  it("names the scene's parts in the speed log, the way the flight's reader asks for them", () => {
    for (const job of ['SeaTick', 'SeaStep', 'SeaStage', 'SeaHull', 'SeaWater', 'SeaWrecks', 'SeaSound']) {
      expect(tick.match(new RegExp(`THEATER_SPEED_SCOPE\\(${job}\\);`, 'g')), job).toHaveLength(1);
    }
    expect(tick.match(/THEATER_SPEED_SCOPE\(SeaMarks\);/g)).toHaveLength(2);
    // (the whole frame's name stands before the first of its parts)
    expect(tick.indexOf('THEATER_SPEED_SCOPE(SeaTick);')).toBeLessThan(tick.indexOf('THEATER_SPEED_SCOPE(SeaStep);'));
  });
});
