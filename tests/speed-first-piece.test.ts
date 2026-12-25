// Where a live land battle's first piece of news spends its time (speed thread, 25 December 2026). On the Mac every live
// land battle stood 0.5 to 1.3 s about ten frames after its field first showed: the frame that takes the rules' first
// piece makes the dressed men's parts (about 4 ms a part, LandCloth.cpp) and the vehicles' bodies (about 4 ms a vehicle,
// MakeBodies). The log said how long, not on what. Two lines now say it, and Tools/speed_night/firstpiece.py reads them
// with the game's older lines. Held here: the lines' wording against the reader, and the reader on logs of the test's own.
// @ts-ignore (node's own modules: the test writes small logs and runs the reader on them)
import { spawnSync } from 'node:child_process';
// @ts-ignore
import { mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

const reader = 'unreal/TheaterCommand/Tools/speed_night/firstpiece.py';
const battle = 'unreal/TheaterCommand/Source/TheaterCommand/Battle/';
const cloth: string = readFileSync(`${battle}LandCloth.cpp`, 'utf8');
const land: string = readFileSync(`${battle}LandBattle.cpp`, 'utf8');
const live: string = readFileSync(`${battle}LandBattleLive.cpp`, 'utf8');
const night: string = readFileSync('unreal/TheaterCommand/Tools/speed_night/night-speed.sh', 'utf8');

/** The one log line of the source that begins so, as the game would print it: every number of its format a plain one. */
function printed(source: string, begins: string, numbers: number[]): string {
  const at: number = source.indexOf(`TEXT("${begins}`);
  expect(at, begins).toBeGreaterThan(0);
  const format: string = source.slice(at + 6, source.indexOf('")', at));
  let k = 0;
  const line: string = format.replace(/%s/g, '').replace(/%\.?\d*[df]/g, (spec: string) => {
    const value: number = numbers[k++ % numbers.length];
    return spec.endsWith('f') && spec !== '%.0f' ? value.toFixed(Number(spec[2])) : String(value);
  });
  return `[2026.12.27-02.56.53:900][113]LogTheater: Display: ${line}\n`;
}
function read(logs: Record<string, string>): string {
  const dir = mkdtempSync(join(tmpdir(), 'firstpiece-'));
  const paths: string[] = Object.keys(logs).map((name: string) => {
    writeFileSync(join(dir, `${name}.log`), logs[name]);
    return join(dir, `${name}.log`);
  });
  const run = spawnSync('python3', ['-I', reader, ...paths], { encoding: 'utf8' });
  expect(run.status).toBe(0);
  return run.stdout;
}
const opened = '[2026.12.27-02.56.52:254][102]LogTheater: Display: Land battle: normandy-1944 opened: the ground built in 1.22 s and laid in 4.17 s, the men in 1.37 s (0), the tanks in 0.41 s (0)\n';
const grown = '[2026.12.27-02.56.53:900][113]LogTheater: Display: Land battle: the men dressed in cloth: 12 sets, 266 parts made now, 266 in all, bones for 960 men; 1031 ms\n';
const first = '[2026.12.27-02.56.53:977][113]LogTheater: Display: Land battle (live): a slow piece, 1235 ms at 0.0 s (97 KB, piece 1 of this frame; 814 men, 856 tracks, 42 vehicles, 42 new): '
  + 'read 1, play 0, men 5, crowd 1031, tanks 2, mapped and bodies made 196\n';

describe('the first piece of a live land battle says where its time goes', () => {
  it('the dressed men: a clock on the points laid, the engine\'s build, the parts and the inks, emptied by every growth', () => {
    expect(cloth).toContain('struct FDressClock');
    expect(cloth).toMatch(/DressClock = FDressClock\(\);\s+if \(bAgain\)/);
    expect(cloth).toMatch(/DressClock\.Describe \+= BuildFrom - DescribeFrom;\s+DressClock\.Build \+= FPlatformTime::Seconds\(\) - BuildFrom;/);
    expect(cloth).toMatch(/const FDressLap InkLap\(DressClock\.Ink\);/);
    expect(cloth).toMatch(/const FDressLap PartLap\(DressClock\.Part\);/);
    // (its older line stays as it was, word for word: the night's script and its readers go by it)
    expect(cloth).toContain('TEXT("Land battle: the men dressed in cloth: %d sets, %d parts made now, %d in all, bones for %d men; %.0f ms")');
    expect(night).toContain('the men dressed in cloth: .* parts made now');
  });
  it('the bodies: every lap gives its time to one count, and the line comes only where a body was made', () => {
    const from: number = land.indexOf('void ALandBattle::MakeBodies(int32 FromVehicle)');
    const body: string = land.slice(from, land.indexOf('\n}\n', from));
    for (const count of ['BodyRestS', 'BodyFarS', 'BodyInkS', 'BodyCompS', 'BodyFillS', 'BodySectS']) {
      expect(body, count).toContain(`BodyLap(${count});`);
    }
    expect((body.match(/BodyLap\(BodyFillS\);\s+BodyPoints \+= P\.Num\(\);/g) ?? []).length).toBe(3);
    expect(body).toMatch(/if \(BodiesMade > 0\)\s+\{\s+UE_LOG/);
    // (the vehicles' own line stays last and as it was)
    expect(body.lastIndexOf('the vehicles as the war leaves them ON (armourskin, release 2): %s')).toBeGreaterThan(body.indexOf('if (BodiesMade > 0)'));
  });
  it('the reader takes both new lines as the game words them', () => {
    const split: string = printed(cloth, 'Land battle: the dressed men\'s %d meshes', [240, 412000, 610000, 410, 480, 60, 55, 26]);
    const bodies: string = printed(land, 'Land battle: %d bodies of %d vehicles made in', [1260, 42, 190, 310000, 95, 40, 38, 12, 3, 2]);
    const out: string = read({ split: opened + grown + split + bodies + first });
    expect(out).toContain('split: normandy-1944: the field\'s frame: the ground built 1.22 s and laid 4.17 s, then the men 1.37 s and the tanks 0.41 s with nobody on the field yet');
    expect(out).toContain('THE FIRST PIECE STOOD 1235 ms (814 men, 42 vehicles): the dressed men 1031, the bodies and their mapping 196, the rest 8');
    expect(out).toContain('the dressed men: 266 parts made in 1031 ms over 1 growth, 3.9 ms a part');
    expect(out).toContain('240 meshes of 412000 points: laid into the engine\'s description 410, the engine\'s build 480, the parts\' components 60, the inks and their pictures 55, the rest 26');
    expect(out).toContain('THE DEAR PART: the engine\'s build, 480 of 1031 ms (47%); other cores could do 40% of it');
    expect(out).toContain('the bodies: 1260 of 42 vehicles made in 190 ms, 4.5 ms a vehicle (310000 points): their components 95, the points laid 40, '
      + 'the sections handed to the engine 38, the vehicles\' inks 12, the far crowd\'s enlisting 3, the rest 2');
    expect(out).toContain('THE DEAR PART: their components, 95 of 190 ms (50%); other cores could do 21% of it');
    expect(out).not.toContain('has not the line');
  });
  it('the reader takes the slow piece as the game words it, a reset and one in the fight told apart', () => {
    expect(live).toContain('TEXT("Land battle (live): a slow piece%s, %.0f ms at %.1f s (%d KB%s, piece %d of this frame; %d men, %d tracks, %d vehicles, %d new): '
      + 'read %.0f, play %.0f, men %.0f, crowd %.0f, tanks %.0f, mapped and bodies made %.0f")');
    const reset: string = first.replace('1235 ms at 0.0 s (97 KB,', '169 ms at 0.5 s (161 KB, a reset, vehicles kept,').replace('crowd 1031', 'crowd 163').replace('made 196', 'made 0');
    const fight: string = first.replace('1235 ms at 0.0 s', '192 ms at 107.1 s').replace('men 5, crowd 1031, tanks 2', 'men 67, crowd 0, tanks 67').replace('made 196', 'made 57');
    const out: string = read({ older: opened + grown + first + reset + fight, raid: '[2026.12.27-01.00.00:000][ 10]LogTheater: Display: Air battle: the raid begins\n' });
    expect(out).toContain('a later slow piece, a reset: 169 ms at 0.5 s: read 1, men 5, the dressed men 163, tanks 2, the bodies and their mapping 0');
    expect(out).toContain('a later slow piece, in the fight: 192 ms at 107.1 s: read 1, men 67, the dressed men 0, tanks 67, the bodies and their mapping 57');
    // (a game before these lines: said, and the rest given)
    expect(out).toContain('this game has not the line that splits that time');
    expect(out).toContain('the bodies: this game has not the line that splits their time');
    expect(out).toContain('raid: no live land battle in this log');
  });
  it('with no log named it says how it is used and reads nothing', () => {
    const run = spawnSync('python3', ['-I', reader], { encoding: 'utf8' });
    expect(run.status).toBe(2);
    expect(run.stderr).toContain('python3 -I firstpiece.py A.log [B.log ...]');
  });
});
