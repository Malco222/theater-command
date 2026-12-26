// The parts of an air battle's frame carry names in the speed log (26 December 2026), and a reader sorts a log's long
// pictures by them. In the Mac's air battles of 24 December 112 of 500 long pictures of the game thread had no cause the
// log could give: the scene's own frame had no name, where a sea battle's and a land battle's have. Held here, in the
// source's own words: that each part has its name once, at the head of that part, and that nothing else was changed for
// it; and that the reader names the innermost job that holds a long picture.
// @ts-ignore (node's own modules: the test reads the game's sources)
import { execFileSync } from 'node:child_process';
// @ts-ignore (as above)
import { mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
// @ts-ignore (as above)
import { tmpdir } from 'node:os';
// @ts-ignore (as above)
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

const air: string = readFileSync('unreal/TheaterCommand/Source/TheaterCommand/Battle/AirBattle.cpp', 'utf8');
const reader = 'unreal/TheaterCommand/Tools/speed_night/stutters.py';

/** A function of the scene, from its first line to the brace that closes it at the line's start. */
function body(name: string): string {
  const found = new RegExp(`^[A-Za-z].*AAirBattle::${name}\\(`, 'm').exec(air);
  expect(found, name).not.toBeNull();
  return air.slice(found!.index, air.indexOf('\n}', found!.index) + 2);
}

const PARTS: [string, string][] = [
  ['Feed', 'AirFeed'], ['Draw', 'AirDraw'], ['DrawSky', 'AirSky'], ['PlayEffects', 'AirEffects'], ['AimEye', 'AirEye'],
  ['PlaceTags', 'AirTags'], ['Play', 'AirSound'], ['TakeShots', 'AirPictures'],
];

describe('an air battle\'s frame, by name in the speed log', () => {
  it('names the whole frame once the scene stands, and each part at its head', () => {
    const tick = body('Tick');
    const whole = tick.indexOf('THEATER_SPEED_SCOPE(AirTick);');
    expect(whole).toBeGreaterThan(tick.indexOf('if (!bBegun || !State.IsValid())'));
    for (const part of ['Feed();', 'S.Show.Advance(S.BattleT);', 'AimEye(Real);', 'Draw(Real);', 'DrawSky();', 'Play(Real);']) {
      expect(tick.indexOf(part), part).toBeGreaterThan(whole);
    }
    for (const [name, job] of PARTS) {
      expect(body(name).split('\n').slice(0, 5).join('\n'), name).toContain(`THEATER_SPEED_SCOPE(${job});`);
    }
    for (const job of ['AirTick', 'AirShow', 'AirStage', 'AirCopies', 'AirShapeMade', 'AirNearMade', ...PARTS.map((p) => p[1])]) {
      expect(air.split(`THEATER_SPEED_SCOPE(${job});`).length, job).toBe(2);
    }
  });

  it('names a shape only where it is made, not where it is looked up', () => {
    const making = body('ShapeFor').split('if (!Shapes.Contains(ShapeKey))');
    expect(making).toHaveLength(2);
    expect(making[0]).not.toContain('AirShapeMade');
    expect(making[1]).toMatch(/^\n\t\{\n(?:\t\t\/\/.*\n)*\t\tON_SCOPE_EXIT\n\t\t\{\n.*\n\t\t\};\n\t\tTHEATER_SPEED_SCOPE\(AirShapeMade\);/);
    expect(body('PlaneNear')).toMatch(/if \(bNear && !Made->bNearMade\)\n\t\{\n\t\tTHEATER_SPEED_SCOPE\(AirNearMade\);/);
  });
});

describe('stutters.py', () => {
  it('puts a long picture under the innermost job that holds it', () => {
    const line = (game: number, jobs: string) => `[2026.12.27-05.00.00:000][  1]LogTheater: Display: Speed: a long frame, ${game} ms (game ${game}, draw 16.0, `
      + `graphics chip 14.0 ms); its jobs in ms (inner jobs counted in their outer ones too): ${jobs}`;
    const dir = mkdtempSync(join(tmpdir(), 'stutters-'));
    try {
      writeFileSync(join(dir, 'a.log'), [
        line(900, 'AirTick 890.0, AirShapeMade 880.0'), // (before the battle opened: not read)
        'LogTheater: Display: Air battle: the opening held 5.7 s',
        line(60, 'AirTick 57.0, AirDraw 54.0, AirNearMade 50.0, PlayerTick 1.0'),
        line(40, 'AirTick 38.0, AirDraw 36.0, AirNearMade 30.0, PlayerTick 1.0'),
        line(35, 'EffectsKitOnWorker 29.0, AirTick 28.0, EffectsWait 27.0'),
        line(50, 'AirTick 6.0, PlayerTick 1.0'),
        line(12, 'AirTick 10.0'), // (long by the chip alone: not looked at)
      ].join('\n'));
      const said = String(execFileSync('python3', ['-I', reader, join(dir, 'a.log')]));
      expect(said).toContain('1 logs, 4 long pictures by the game thread (26 ms or more)');
      expect(said).toMatch(/ 2 {2}AirNearMade +middle +60\.0 ms, most +60\.0/);
      expect(said).toMatch(/ 1 {2}EffectsWait +middle +35\.0 ms/);
      expect(said).toMatch(/ 1 {2}nothing with a name +middle +50\.0 ms/);
    } finally {
      rmSync(dir, { recursive: true });
    }
  });
});
