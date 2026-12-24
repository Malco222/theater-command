// tc.Speed.Size (the 3D game's land battles drawn a little smaller while the graphics chip falls short), row
// "picturesize" of release 2's ship list: ON since 24 December 2026, by Brian's pick "Draw busy battles smaller".
//
// The card promised four things, held here against the game's own sources: only in land battles, never under 85
// hundredths of its size each way, working for 50 pictures a second, and a switch on OPTIONS that turns it off. The
// arithmetic itself is tried against made-up chips in unreal/TheaterCommand/Tools/speed/speed_rules_test.cpp.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const game = 'unreal/TheaterCommand/Source/TheaterCommand/';
const read = (file: string): string => readFileSync(game + file, 'utf8');
const speed = read('Campaign/TheaterSpeed.cpp');
/** One function's text: from its heading to the next line that closes a function. */
const body = (heading: string): string => {
  const from = speed.indexOf(heading);
  expect(from, heading).toBeGreaterThan(0);
  return speed.slice(from, speed.indexOf('\n\t}\n', from));
};

describe('the picture drawn smaller in the heaviest land battles', () => {
  it('ships on, with a switch on OPTIONS that says what it does and what off is', () => {
    const rows = read('Release2Ship.cpp').split('\n').filter((line) => line.includes('{ TEXT("picturesize"), '));
    expect(rows).toHaveLength(1);
    expect(rows[0]).toMatch(/EKind::Variable, TEXT\("Speed: [^"]+"\), TEXT\("[^"]{80,}Off: [^"]+"\), TEXT\("tc\.Speed\.Size"\), true, /);
  });

  it('acts in a land battle alone: from the battle\'s lay of its lighter frame to the lift of it', () => {
    expect(speed).toMatch(/TEXT\("tc\.Speed\.SizeTable"\), 0,/);
    expect(body('static void TickPictureSize(')).toContain('const bool bHere = bSizeLandBattle || CVarSizeTable.GetValueOnGameThread() != 0;');
    // (whichever of the file's other switches are on: the mark is set before the first way out of the lay)
    const lay = body('void LayLeanLand(');
    expect(lay.indexOf('bSizeLandBattle = true;')).toBeGreaterThan(0);
    expect(lay.indexOf('bSizeLandBattle = true;')).toBeLessThan(lay.indexOf('return;'));
    const lift = body('void LiftLeanLand(');
    expect(lift.indexOf('bSizeLandBattle = false;')).toBeGreaterThan(0);
    expect(lift.slice(0, lift.indexOf('bSizeLandBattle = false;'))).not.toContain('return;');
  });

  it('gives the picture its own size back when the battle is over', () => {
    expect(body('static void TickPictureSize(')).toMatch(/\|\| !bHere\)\s*\{\s*if \(bOurs && PictureSize\.Share < 1\.0\)\s*\{\s*Drawn->Set\(SizeOwn, ECVF_SetByCode\);/);
  });

  it('works for 50 pictures a second and never goes under 85 hundredths', () => {
    expect(speed).toMatch(/TEXT\("tc\.Speed\.SizeAim"\), 50\.0f,/);
    expect(speed).toMatch(/TEXT\("tc\.Speed\.SizeLeast"\), 0\.85f,/);
  });
});
