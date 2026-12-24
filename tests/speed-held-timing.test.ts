// The in-battle timing's held views, timed (the 3D game, Look/WholeLook.cpp): "-TheaterLookTimeHold=" pauses a battle and
// takes a still under each setting. The second before each still is timed as a window is, and said in the log ("held
// still:"): what the picture costs with nothing in it moving, sent or made. Beside the windows timed just before the
// hold it tells a fight that is slow by what is in the picture from one that is slow by what moves and is sent again
// every frame. Held here: only that second is timed, frames over a tenth of a second are left out, the sums begin
// afresh at each setting and each hold, nothing else of the hold is changed, and the night's readers do not take the new
// line for a hold's beginning or end.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand';
const look = readFileSync(`${root}/Source/TheaterCommand/Look/WholeLook.cpp`, 'utf8');
const hold = look.slice(look.indexOf('bool TickLookHold(float DeltaSeconds)'), look.indexOf('bool TickLookTime(float DeltaSeconds)'));

describe('a held view is timed under each setting', () => {
  it('times the second before the still, as a window is timed', () => {
    expect(hold).toMatch(/if \(!bLookTimeHoldShot && LookTimeHoldIn >= 0\.5f && LookTimeHoldIn < 1\.5f && DeltaSeconds <= 0\.1f\)\s*\{\s*\+\+LookTimeHeldFrames;\s*LookTimeHeldSum \+= DeltaSeconds;/);
    expect(hold).toContain('LookTimeHeldGame += FPlatformTime::ToMilliseconds(GGameThreadTime);');
    expect(hold).toContain('LookTimeHeldDraw += FPlatformTime::ToMilliseconds(GRenderThreadTime);');
    expect(hold).toContain('LookTimeHeldChip += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());');
  });

  it('says it once a setting, before the still is asked, and only with frames to speak of', () => {
    const said = hold.indexOf('held still: %.1f frames a second (game %.2f ms, draw %.2f ms, graphics chip %.2f ms), %d frames timed');
    const still = hold.indexOf('FScreenshotRequest::RequestScreenshot(File, false, false);');
    expect(said).toBeGreaterThan(0);
    expect(said).toBeLessThan(still);
    expect(hold.match(/held still:/g)).toHaveLength(1);
    expect(hold.slice(0, said)).toMatch(/if \(LookTimeHeldFrames > 0 && LookTimeHeldSum > 0\.0\)\s*\{\s*UE_LOG\([^\n]*$/);
    // (the still, its file and its own line are as they were)
    expect(hold).toContain('FString::Printf(TEXT("held-%d-%s.png"), LookTimeHoldAt + 1, *LookTimeSets[LookTimeHoldStep].Name)');
    expect(hold).toContain('TEXT("Whole look timing: view %d, %s: still %s")');
  });

  it('begins its sums afresh at each setting and at each hold', () => {
    const fresh = /LookTimeHeldFrames = 0;\s*LookTimeHeldSum = LookTimeHeldGame = LookTimeHeldDraw = LookTimeHeldChip = 0\.0;/g;
    expect(hold.match(fresh)).toHaveLength(2);
    expect(hold).toMatch(/bLookTimeHoldShot = false;\s*LookTimeHeldFrames = 0;[^\n]*\n[^\n]*\n\s*UGameplayStatics::SetGamePaused\(World, true\);/);
    expect(hold).toMatch(/if \(LookTimeHoldIn >= 3\.0f\)\s*\{\s*LookTimeHoldIn = 0\.0f;\s*bLookTimeHoldShot = false;\s*LookTimeHeldFrames = 0;/);
  });

  it('is not taken for a hold\'s beginning or end by the night\'s readers', () => {
    const line = 'Whole look timing: view 1, four, held still: 59.8 frames a second (game 3.10 ms, draw 16.60 ms, graphics chip 14.20 ms), 60 frames timed';
    for (const reader of ['norstorm.py', 'settle.py']) {
      const text = readFileSync(`${root}/Tools/speed_night/${reader}`, 'utf8');
      const held = text.match(/HELD = re\.compile\(r'([^']+)'\)/);
      expect(held).not.toBeNull();
      expect(new RegExp(held![1]).test(line)).toBe(false);
      expect(new RegExp(held![1]).test('Whole look timing: view 1 held, 100 s after the field was laid')).toBe(true);
    }
    for (const reader of ['bill.py', 'gputurns.py', 'viewbill.py']) {
      const text = readFileSync(`${root}/Tools/speed_night/${reader}`, 'utf8');
      expect(text).toContain('Whole look timing: window (\\d+), (.+?): ');
      expect(/Whole look timing: window (\d+), (.+?): /.test(line)).toBe(false);
    }
  });
});
