// The effects kit's end of a land battle's frame, timed in its parts (the 3D game, Effects/BattleEffects.cpp). The scene
// starts the kit's Draw on a worker (TickBegin), draws its men and tanks, and ends it (TickEnd): waits for the worker,
// sends the smoke, and does what was asked of the kit meanwhile. That end is the game thread's largest named job in a
// fight at the player's own pace, and the speed log said only its sum. The three parts are now jobs of their own in
// the speed log (EffectsWait, EffectsSend, EffectsAsked), and the worker's own time for the Draw stands beside them
// (EffectsKitOnWorker). Held here: only measured. The wait, the laying and the asked work are the same calls in the
// same order, the worker's time is taken only while the speed log is written and read only after its task has ended,
// and the scenes that draw the kit on their own thread (air and sea, Tick) pass none of it.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand';
const cpp = readFileSync(`${root}/Source/TheaterCommand/Effects/BattleEffects.cpp`, 'utf8');
const header = readFileSync(`${root}/Source/TheaterCommand/Effects/BattleEffects.h`, 'utf8');
const speed = readFileSync(`${root}/Source/TheaterCommand/Campaign/TheaterSpeed.h`, 'utf8');
const begin = cpp.slice(cpp.indexOf('FBattleJolt FBattleEffects::TickBegin('), cpp.indexOf('void FBattleEffects::TickEnd()'));
const end = cpp.slice(cpp.indexOf('void FBattleEffects::TickEnd()'), cpp.indexOf('bool FBattleEffects::Ahead('));

describe('the effects\' end of a frame is timed in its parts', () => {
  it('times the wait for the worker, the sending and the asked work each under its own name, in that order', () => {
    const wait = end.indexOf('THEATER_SPEED_SCOPE(EffectsWait);');
    const send = end.indexOf('THEATER_SPEED_SCOPE(EffectsSend);');
    const asked = end.indexOf('THEATER_SPEED_SCOPE(EffectsAsked);');
    expect(wait).toBeGreaterThan(0);
    expect(send).toBeGreaterThan(wait);
    expect(asked).toBeGreaterThan(send);
    // (each scope holds its own call and no other: the wait ends before the laying begins)
    expect(end).toMatch(/int32 Drawn = 0;\s*\{\s*THEATER_SPEED_SCOPE\(EffectsWait\);\s*Drawn = Drawing\.GetResult\(\);[^\n]*\n\s*\}/);
    expect(end).toMatch(/\{\s*THEATER_SPEED_SCOPE\(EffectsSend\);\s*Lay\(DrawNow, DrawEye, Drawn, DrawDay, Frame\);\s*\}/);
    expect(end).toMatch(/THEATER_SPEED_SCOPE\(EffectsAsked\);\s*for \(TUniqueFunction<void\(\)>& Work : Asked\)\s*\{\s*Work\(\);\s*\}\s*\}\s*$/);
    // (the names are their own: a scope's name is its line in the log)
    for (const name of ['EffectsWait', 'EffectsSend', 'EffectsAsked']) {
      // (the sending has a second place: Tick's own, where a scene draws the kit on its own thread)
      expect(cpp.match(new RegExp(`THEATER_SPEED_SCOPE\\(${name}\\)`, 'g'))).toHaveLength(name === 'EffectsSend' ? 2 : 1);
    }
    expect(cpp).toContain('#include "Campaign/TheaterSpeed.h"');
  });

  it('does what it did, in the order it did it', () => {
    expect(end).toMatch(/^void FBattleEffects::TickEnd\(\)\s*\{\s*if \(!bDrawing\)\s*\{\s*return;\s*\}/);
    const order = ['Drawn = Drawing.GetResult();', 'Drawing = UE::Tasks::TTask<int32>();', 'bDrawing = false;', 'const FPuffFrameRef Frame = MoveTemp(DrawFrame);', 'DrawFrame.Reset();',
      'Lay(DrawNow, DrawEye, Drawn, DrawDay, Frame);', 'TArray<TUniqueFunction<void()>> Asked = MoveTemp(Held);', 'Held.Reset();', 'Work();'];
    let at = 0;
    for (const step of order) {
      const found = end.indexOf(step, at);
      expect(found, step).toBeGreaterThan(-1);
      expect(end.indexOf(step, found + 1), `${step} once`).toBe(-1);
      at = found;
    }
  });

  it('takes the worker\'s own time only while the speed log is written, and reads it only once the task has ended', () => {
    expect(header).toMatch(/UE::Tasks::TTask<int32> Drawing;\s*bool bDrawing = false;\n(?:\s*\/\/[^\n]*\n)*\s*uint64 DrawCycles = 0;/);
    // (asked on the game thread as the task is made, not from the worker)
    expect(begin).toMatch(/bDrawing = true;\s*DrawCycles = 0;\s*Drawing = UE::Tasks::Launch\(TEXT\("Battle effects: the kit's Draw"\), \[this, Now, Sight, Frame = DrawFrame, bFilm = IsPictured\(\), bTimed = TheaterSpeed::IsLogging\(\)\]\(\)/);
    // (round the Draw and the lean frame's filling, which is the worker's work too)
    expect(begin).toMatch(/const uint64 Began = bTimed \? FPlatformTime::Cycles64\(\) : 0;\s*const int32 Drawn = static_cast<int32>\(Core\.Draw\(Now, Sight\)\);\s*if \(Frame\.IsValid\(\)\)\s*\{\s*FillFrame\(\*Frame, Drawn, bFilm\);\s*\}\s*if \(bTimed\)\s*\{\s*DrawCycles = FPlatformTime::Cycles64\(\) - Began;[^\n]*\n\s*\}\s*return Drawn;/);
    // (read after GetResult, which returns when the task has ended, and told to the speed log as a job of that frame)
    const got = end.indexOf('Drawn = Drawing.GetResult();');
    const read = end.indexOf('if (DrawCycles != 0)');
    expect(read).toBeGreaterThan(got);
    expect(end).toMatch(/if \(DrawCycles != 0\)\s*\{\s*static const int32 KitSlot = TheaterSpeed::SlotFor\(TEXT\("EffectsKitOnWorker"\)\);\s*TheaterSpeed::AddTime\(KitSlot, DrawCycles\);\s*DrawCycles = 0;\s*\}/);
    expect(cpp.match(/DrawCycles/g)).toHaveLength(5);
    // (the speed log's own doors, as its scopes use them)
    expect(speed).toContain('int32 SlotFor(const TCHAR* Name);');
    expect(speed).toContain('void AddTime(int32 Slot, uint64 Cycles);');
    expect(speed).toContain('bool IsLogging();');
  });

  it('leaves the scenes that draw the kit on their own thread as they were', () => {
    const tick = cpp.slice(cpp.indexOf('FBattleJolt FBattleEffects::Tick('), cpp.indexOf('FBattleJolt FBattleEffects::TickBegin('));
    // (under names of their own since 26 December 2026, tc.Speed.SeaAside: a sea battle's log had no word for the kit)
    expect(tick.match(/THEATER_SPEED_SCOPE\((\w+)\)/g)).toEqual(['THEATER_SPEED_SCOPE(EffectsKitHere)', 'THEATER_SPEED_SCOPE(EffectsSend)']);
    expect(tick).not.toContain('DrawCycles');
    expect(tick).toMatch(/TickEnd\(\);[\s\S]*THEATER_SPEED_SCOPE\(EffectsKitHere\);\s*Drawn = Core\.Draw\(Now, Sight\);[\s\S]*THEATER_SPEED_SCOPE\(EffectsSend\);\s*Lay\(Now, Eye, Drawn, Day, Frame\);/);
  });

  it('has a reader that lays the parts out five seconds at a time', () => {
    const phases = readFileSync(`${root}/Tools/speed_night/phases.py`, 'utf8');
    expect(phases).toContain('SMOKE = ["LandEffectsEnd", "EffectsWait", "EffectsSend", "EffectsAsked", "EffectsKitOnWorker", "LandDrawMen", "LandDrawArmour"]');
    expect(phases).toContain('jobs = SMOKE if argv[2:] == ["smoke"] else argv[2:] or JOBS');
  });
});
