// The in-battle timing's held views, timed (the 3D game, Look/WholeLook.cpp): "-TheaterLookTimeHold=" pauses a battle and
// takes a still under each setting. The view is timed as a window is, twice under each setting, and said in the log:
// the second before the still ("held still:") and the last second under the setting ("held still again:"). What the
// picture costs with nothing in it moving, sent or made: beside the windows timed just before the hold it tells a fight
// that is slow by what is in the picture from one that is slow by what moves and is sent again every frame, and the
// two readings of one standing picture say how far such a figure can be trusted. Held here: only those two seconds are
// timed, frames over a tenth of a second are left out, the sums begin afresh after each reading and at each hold,
// nothing else of the hold is changed, and the night's readers do not take the new lines for a hold's beginning or end.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand';
const look = readFileSync(`${root}/Source/TheaterCommand/Look/WholeLook.cpp`, 'utf8');
const hold = look.slice(look.indexOf('bool TickLookHold(float DeltaSeconds)'), look.indexOf('bool TickLookTime(float DeltaSeconds)'));

describe('a held view is timed under each setting', () => {
  it('times the second before the still and the last second of the setting, as a window is timed', () => {
    expect(hold).toContain('const bool bTimedBefore = !bLookTimeHoldShot && LookTimeHoldIn >= 0.5f && LookTimeHoldIn < 1.5f;');
    expect(hold).toContain('const bool bTimedAfter = bLookTimeHoldShot && LookTimeHoldIn >= 2.0f && LookTimeHoldIn < 3.0f;');
    expect(hold).toMatch(/if \(\(bTimedBefore \|\| bTimedAfter\) && DeltaSeconds <= 0\.1f\)\s*\{\s*\+\+LookTimeHeldFrames;\s*LookTimeHeldSum \+= DeltaSeconds;/);
    expect(hold).toContain('LookTimeHeldGame += FPlatformTime::ToMilliseconds(GGameThreadTime);');
    expect(hold).toContain('LookTimeHeldDraw += FPlatformTime::ToMilliseconds(GRenderThreadTime);');
    expect(hold).toContain('LookTimeHeldChip += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());');
  });

  it('says each reading once, the first before the still is asked, and only with frames to speak of', () => {
    const line = hold.indexOf('TEXT("Whole look timing: view %d, %s, %s: %.1f frames a second (game %.2f ms, draw %.2f ms, graphics chip %.2f ms), %d frames timed")');
    expect(line).toBeGreaterThan(0);
    expect(hold.slice(0, line)).toMatch(/const auto SayHeld = \[\]\(const TCHAR\* Which\)\s*\{\s*if \(LookTimeHeldFrames > 0 && LookTimeHeldSum > 0\.0\)\s*\{\s*UE_LOG\([^\n]*$/);
    expect(hold.match(/SayHeld\(TEXT\("held still"\)\);/g)).toHaveLength(1);
    expect(hold.match(/SayHeld\(TEXT\("held still again"\)\);/g)).toHaveLength(1);
    // (the first reading is said as the still is asked, before the request; the second as the setting ends)
    expect(hold).toMatch(/if \(!bLookTimeHoldShot && LookTimeHoldIn >= 1\.5f\)\s*\{\s*bLookTimeHoldShot = true;\s*SayHeld\(TEXT\("held still"\)\);\s*const FString File = /);
    expect(hold).toMatch(/if \(LookTimeHoldIn >= 3\.0f\)\s*\{\s*SayHeld\(TEXT\("held still again"\)\);\s*LookTimeHoldIn = 0\.0f;\s*bLookTimeHoldShot = false;/);
    // (the still, its file and its own line are as they were)
    expect(hold).toContain('FString::Printf(TEXT("held-%d-%s.png"), LookTimeHoldAt + 1, *LookTimeSets[LookTimeHoldStep].Name)');
    expect(hold).toContain('FScreenshotRequest::RequestScreenshot(File, false, false);');
    expect(hold).toContain('TEXT("Whole look timing: view %d, %s: still %s")');
  });

  it('begins its sums afresh after each reading and at each hold', () => {
    const fresh = /LookTimeHeldFrames = 0;\s*LookTimeHeldSum = LookTimeHeldGame = LookTimeHeldDraw = LookTimeHeldChip = 0\.0;/g;
    expect(hold.match(fresh)).toHaveLength(2);
    // (inside the saying itself, after the line, whether or not there was one to say)
    expect(hold).toMatch(/LookTimeHeldChip \/ LookTimeHeldFrames, LookTimeHeldFrames\);\s*\}\s*LookTimeHeldFrames = 0;[^\n]*\n[^\n]*\n\s*\};/);
    expect(hold).toMatch(/bLookTimeHoldShot = false;\s*LookTimeHeldFrames = 0;[^\n]*\n[^\n]*\n\s*UGameplayStatics::SetGamePaused\(World, true\);/);
  });

  it('is not taken for a hold\'s beginning or end by the night\'s readers', () => {
    const lines = [
      'Whole look timing: view 1, all, held still: 59.8 frames a second (game 3.10 ms, draw 16.60 ms, graphics chip 14.20 ms), 60 frames timed',
      'Whole look timing: view 2, base, held still again: 59.9 frames a second (game 3.05 ms, draw 16.61 ms, graphics chip 16.90 ms), 60 frames timed',
    ];
    for (const reader of ['norstorm.py', 'settle.py']) {
      const text = readFileSync(`${root}/Tools/speed_night/${reader}`, 'utf8');
      const held = text.match(/HELD = re\.compile\(r'([^']+)'\)/);
      expect(held).not.toBeNull();
      for (const line of lines) {
        expect(new RegExp(held![1]).test(line)).toBe(false);
      }
      expect(new RegExp(held![1]).test('Whole look timing: view 1 held, 100 s after the field was laid')).toBe(true);
    }
    for (const reader of ['bill.py', 'gputurns.py', 'viewbill.py']) {
      const text = readFileSync(`${root}/Tools/speed_night/${reader}`, 'utf8');
      expect(text).toContain('Whole look timing: window (\\d+), (.+?): ');
      for (const line of lines) {
        expect(/Whole look timing: window (\d+), (.+?): /.test(line)).toBe(false);
      }
    }
  });
});
