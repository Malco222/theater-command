// Three savings that leave the picture as it is, and the first flight in Brian's own window (25 December 2026).
// Brian, 25 December: "i dont want to compromise the graphics but finding ways to make it run smoother". Three things
// the game did for nobody, each behind a switch that is OFF as it comes until the MacBook Air has timed it:
//   tc.Speed.TidyBattle    the engine's clear-out kept out of a battle's fight. The rule of November asks for it behind
//                          any pause of a quarter of a second; in a fight that made a real stop twice as long (the
//                          Mac, 24 December: a stop of 266 ms followed at once by a frame of 247, 229 of them the
//                          clear-out). Behind the battle's own load it is still taken, and at the battle's end.
//   tc.Speed.HoldAway      the campaign table put away under an air or a sea battle no longer has its lettering,
//                          standards and smoke worked out every frame (the whole-game thread's find: 1.0 to 1.9 ms);
//                          done once as it is brought back, as a land battle has asked for itself since November.
//   tc.Speed.PictureSizes  men and ships take their finer forms by the pixels the picture is DRAWN in. Brian's window
//                          is 2881 by 1786, drawn at half its lines and filled out; the sizes went by the window's
//                          pixels, so the finer men stood twice as far out as meant (the art thread's find). A man's
//                          farthest size and a ship's nearest form are left alone: those would show.
// Every timed land flight so far used the test window (1441 by 878), where the third does nothing: so the Mac's list
// gets its first flights in his own window, speed-own-nor and speed-ownfilm-vin, and two readers, tidybill.py and
// ownside.py. Held here: that the three are off as they come and change nothing then, the rules' own words in the
// source, the arithmetic of the sizes against the game's own headers (compiled where a compiler is at hand), the two
// readers on made-up logs, and the pieces' places and launch words. Nothing here judges a flight.
// @ts-ignore (node's own modules: the test reads the game's sources and runs the Mac's Python tools)
import { spawnSync } from 'node:child_process';
// @ts-ignore
import { mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand';
const source = `${root}/Source/TheaterCommand`;
const tools = `${root}/Tools/speed_night`;
const speed: string = readFileSync(`${source}/Campaign/TheaterSpeed.cpp`, 'utf8');
const head: string = readFileSync(`${source}/Campaign/TheaterSpeed.h`, 'utf8');
const ship: string = readFileSync(`${source}/Release2Ship.cpp`, 'utf8');
const table: string = readFileSync(`${source}/Campaign/CampaignMapActor.cpp`, 'utf8');
const tableHead: string = readFileSync(`${source}/Campaign/CampaignMapActor.h`, 'utf8');
const battle: string = readFileSync(`${source}/Battle/LandBattle.cpp`, 'utf8');
const cloth: string = readFileSync(`${source}/Battle/LandCloth.cpp`, 'utf8');
const clothHead: string = readFileSync(`${source}/Battle/LandCloth.h`, 'utf8');
const pack: string = readFileSync(`${source}/Battle/LandClothPack.h`, 'utf8');
const stage: string = readFileSync(`${source}/Battle/AirStage.cpp`, 'utf8');
const night: string = readFileSync(`${tools}/night-speed.sh`, 'utf8');
const tidybill = `${tools}/tidybill.py`;
const ownside = `${tools}/ownside.py`;
const python: string = String(spawnSync('sh', ['-c', 'command -v python3'], { encoding: 'utf8' }).stdout).trim();
const compiler: string = String(spawnSync('sh', ['-c', 'command -v c++ || command -v g++ || command -v clang++'], { encoding: 'utf8' }).stdout).trim();

function between(text: string, from: string, to: string): string {
  const a = text.indexOf(from);
  expect(a, from).toBeGreaterThanOrEqual(0);
  const b = text.indexOf(to, a + from.length);
  expect(b, to).toBeGreaterThan(a);
  return text.slice(a, b);
}

const T0 = Date.UTC(2026, 11, 27, 4, 0, 0) / 1000;
let frameNo = 0;
function line(t: number, text: string): string {
  const d = new Date(Math.round((T0 + t) * 1000));
  const two = (n: number): string => String(n).padStart(2, '0');
  frameNo += 1;
  return `[${d.getUTCFullYear()}.${two(d.getUTCMonth() + 1)}.${two(d.getUTCDate())}-${two(d.getUTCHours())}.${two(d.getUTCMinutes())}.${two(d.getUTCSeconds())}:`
    + `${String(d.getUTCMilliseconds()).padStart(3, '0')}][${String(frameNo % 1000).padStart(3, ' ')}]LogTheater: Display: ${text}`;
}
const long = (t: number, ms: number, clearOut = 0): string => line(t, `Speed: a long frame, ${ms} ms (game ${ms - 20}.0, draw 9.0, graphics chip 11.0 ms); its jobs in ms (the game thread's): Slate 2.0`
  + (clearOut ? `, EngineClearOut ${clearOut.toFixed(1)}` : '') + ', LandMen 3.1');
const five = (t: number, rate: number, chip: number): string => line(t, `Speed: 5.0 s, ${rate.toFixed(1)} frames a second (worst frame 31 ms); game 9.5 ms, draw 11.0 ms, graphics chip ${chip.toFixed(1)} ms`);

function run(tool: string, logs: Record<string, string>): string {
  const dir: string = mkdtempSync(join(tmpdir(), 'speed-leftovers-'));
  const paths = Object.keys(logs).map((name: string) => {
    writeFileSync(join(dir, name), logs[name] + '\n');
    return join(dir, name);
  });
  const done = spawnSync(python, ['-I', tool, ...paths], { encoding: 'utf8' });
  expect(done.status, String(done.stderr)).toBe(0);
  return String(done.stdout);
}

describe('three switches that are off as they come', () => {
  const names = ['TidyBattle', 'HoldAway', 'PictureSizes'];

  it('each is 0 until the Mac has timed it, said in the head, and on no row of the ship list', () => {
    for (const name of names) {
      expect(speed).toMatch(new RegExp(`TAutoConsoleVariable<int32> CVar${name}\\(\\s*TEXT\\("tc\\.Speed\\.${name}"\\), 0,`));
      expect(head).toMatch(new RegExp(`^ \\*   tc\\.Speed\\.${name} +(\\(with tc\\.Speed\\.TidyAside\\) )?0 \\(default\\): `, 'm'));
      expect(between(head, ` *   tc.Speed.${name} `, ' *   tc.Speed.' + (name === 'PictureSizes' ? 'MonthSpread' : names[names.indexOf(name) + 1]))).toContain('Off until the');
      expect(ship).not.toContain(`tc.Speed.${name}`);
    }
  });

  it('none of the three is asked for by the game itself', () => {
    // (a switch set in code would be on for him untimed: only a launch word or the console sets these)
    for (const text of [speed, table, battle, stage, cloth]) {
      expect(text).not.toMatch(/CVar(TidyBattle|HoldAway|PictureSizes)(\.AsVariable\(\))?->Set\(/);
      expect(text).not.toMatch(/TEXT\("tc\.Speed\.(TidyBattle|HoldAway|PictureSizes)"\)\)->Set\(/);
    }
  });
});

describe('the clear-out kept out of a battle\'s fight (tc.Speed.TidyBattle)', () => {
  const waits = between(speed, 'static bool TidyWaitsForBattle(double Now)', 'static void TidyBehind(double FrameTook)');
  const behind = between(speed, 'static void TidyBehind(double FrameTook)', '// (...and its bound.)');
  const heavy = between(speed, '// (...and its bound.)', 'static void NoteSceneForTidy(bool bScene)');
  const scene = between(speed, 'static void NoteSceneForTidy(bool bScene)', 'static double ProcessSeconds(int32 ProcessId)');

  it('waits only with the switch on, the old rule on, a scene with the picture and its opening over', () => {
    expect(waits).toContain('if (CVarTidyBattle.GetValueOnGameThread() == 0 || CVarTidyAside.GetValueOnGameThread() == 0 || SceneSince <= 0.0)');
    expect(waits).toContain('return In > TidyOpeningMost || (In > TidyOpeningLeast && TidyDoneAt > SceneSince);');
    expect(speed).toContain('static const double TidyOpeningLeast = 5.0, TidyOpeningMost = 45.0;');
  });

  it('counts a clear-out DONE, not one asked for: the engine says so itself', () => {
    // (an ask may be put off a frame, and a longer wait set meanwhile would cancel it)
    const done = between(speed, 'TidiedAt = FPlatformTime::Seconds();\n\t\t\t\t\t\tTidyDoneAt = TidiedAt;', 'bTidyOwed = false;');
    expect(done).toContain('TidyLowMB = 0.0;');
    expect(speed.split('TidyDoneAt = ').length - 1).toBe(2); // (its declaration at 0 and this one place)
  });

  it('leaves a pause in a fight untaken, before the old rule is looked at, and says so at most every ten seconds', () => {
    const left = behind.indexOf('if (FrameTook > 0.25 && TidyWaitsForBattle(FPlatformTime::Seconds()))');
    const asked = behind.indexOf('GEngine->ForceGarbageCollection(false);');
    expect(left).toBeGreaterThanOrEqual(0);
    expect(asked).toBeGreaterThan(left);
    const block = behind.slice(left, behind.indexOf('if (FrameTook > 0.25 && CVarTidyAside.GetValueOnGameThread() != 0 && GEngine'));
    expect(block).toContain('FPlatformTime::Seconds() - TidyLeftSaidAt > 10.0');
    expect(block).toContain('is not taken for the engine\'s clear-out, which waits for the battle\'s end (tc.Speed.TidyBattle)');
    expect(block.trimEnd().endsWith('return;\n\t\t}')).toBe(true);
  });

  it('leaves the bound alone: two gigabytes over the least still asks in the open, battle or not', () => {
    expect(heavy).toContain('static void TidyWhenHeavy(');
    expect(heavy).not.toContain('TidyWaitsForBattle');
    expect(heavy).not.toContain('CVarTidyBattle');
  });

  it('holds the engine\'s own clock off in a player\'s game, and in a test\'s run only at 2', () => {
    expect(scene).toContain('const bool bHoldOff = TidyWaitsForBattle(Now) && (Asked >= 2 || !FApp::IsUnattended());');
    expect(scene).toContain('if (bHoldOff == (TidyEveryWas > 0.0f))');
    expect(scene).toContain('TidyEveryWas = FMath::Max(Was, 1.0f);');
    expect(scene).toContain('Between->Set(3600.0f, ECVF_SetByCode);');
    expect(scene).toContain('is held off while the battle stands, %s %.0f where it was %.0f (tc.Speed.TidyBattle)');
  });

  it('puts the wait back as it was found when the scene is put away, and owes one clear-out', () => {
    const back = scene.slice(scene.indexOf('Between->Set(TidyEveryWas, ECVF_SetByCode);'));
    expect(back).toContain('is let go again, %s back at %.0f, and one is owed; the game holds %.0f MB, %.0f over its least since the last (tc.Speed.TidyBattle)');
    expect(back.indexOf('TidyEveryWas = 0.0f;')).toBeGreaterThan(0);
    expect(back.indexOf('bTidyOwed = true;')).toBeGreaterThan(back.indexOf('TidyEveryWas = 0.0f;'));
    // (the scene's clock: set once as a scene takes the picture, cleared on the table)
    expect(scene).toContain('if (bScene && SceneSince <= 0.0)');
    expect(scene).toMatch(/else if \(!bScene\)\s*\{\s*SceneSince = 0\.0;/);
  });

  it('is told of the scene every frame by the one call the player\'s tick already makes', () => {
    const opens = '\tvoid TrimHighMap(double Height, bool bScene, bool bLandBattle)\n\t{';
    expect(between(speed, opens, 'if (bLandBattle)').slice(opens.length).trim().startsWith('NoteSceneForTidy(bScene);')).toBe(true);
    expect(speed.split('NoteSceneForTidy(').length - 1).toBe(2);
  });

  it('has a reader that uses the switch\'s own opening', () => {
    const reader: string = readFileSync(tidybill, 'utf8');
    expect(reader).toContain('OPENING_LEAST, OPENING_MOST = 5.0, 45.0');
    expect(reader).toContain('Nothing is written; it only reads.');
    expect(reader).not.toMatch(/open\([^)]*['"][wa]['"]/);
  });
});

describe('the reader of clear-outs on made-up flights (tidybill.py)', () => {
  const asBefore = [
    line(0, 'Speed: the log is on'),
    long(3, 120, 40),
    line(10, 'Land battle: the field is laid'),
    long(12, 1300),
    long(12.3, 210, 172),
    line(12.3, 'Speed: the engine\'s clear-out is asked for behind a pause of 1300 ms (tc.Speed.TidyAside)'),
    long(60, 266),
    line(60.01, 'Speed: the engine\'s clear-out is asked for behind a pause of 266 ms (tc.Speed.TidyAside)'),
    long(60.25, 247, 229),
    long(120, 55, 21),
    long(150, 40, 4),
    line(200, 'Land battle: ended at 190 s'),
    long(203, 190, 175),
  ].join('\n');
  const withIt = [
    line(0, 'Speed: the log is on'),
    line(10, 'Land battle: the field is laid'),
    long(12, 1300),
    long(12.3, 210, 172),
    line(12.3, 'Speed: the engine\'s clear-out is asked for behind a pause of 1300 ms (tc.Speed.TidyAside)'),
    line(17.3, 'Speed: the engine\'s own clear-out is held off while the battle stands, gc.TimeBetweenPurgingPendingKillObjects 3600 where it was 300 (tc.Speed.TidyBattle)'),
    long(60, 266),
    line(60.01, 'Speed: a pause of 266 ms in a battle is not taken for the engine\'s clear-out, which waits for the battle\'s end (tc.Speed.TidyBattle)'),
    line(200, 'Land battle: ended at 190 s'),
    line(204, 'Speed: the engine\'s own clear-out is let go again, gc.TimeBetweenPurgingPendingKillObjects back at 300, and one is owed; the game holds 8200 MB, 310 over its least since the last (tc.Speed.TidyBattle)'),
    long(204.1, 230, 210),
  ].join('\n');

  it.skipIf(!python)('says where each clear-out fell, and what stop it lengthened', () => {
    const out = run(tidybill, { 'before.log': asBefore });
    expect(out).toContain('the battle\'s first line 10 s into the run, its end at 200 s');
    expect(out).toMatch(/3\.0 s +frame +120 ms, the clear-out +40\.0 +on the table/);
    expect(out).toMatch(/12\.3 s +battle +2 s +frame +210 ms, the clear-out +172\.0, behind a frame of 1300 ms: a stop of 1510 +opening/);
    expect(out).toMatch(/60\.2 s +battle +50 s +frame +247 ms, the clear-out +229\.0, behind a frame of 266 ms: a stop of 513 +IN THE FIGHT/);
    expect(out).toMatch(/120\.0 s +battle +110 s +frame +55 ms, the clear-out +21\.0 +IN THE FIGHT/);
    expect(out).toMatch(/203\.0 s +battle +193 s +frame +190 ms, the clear-out +175\.0 +after/);
    expect(out).not.toMatch(/the clear-out +4\.0/); // (under 5 ms: not listed)
    expect(out).toContain('asked for behind a pause: 2 times, 1 of them in the fight; pauses left untaken (tc.Speed.TidyBattle): 0');
    expect(out).toContain('IN THE FIGHT: 2 clear-outs seen, 250 ms in all, the worst 229 ms, the longest stop with one in it 513 ms');
  });

  it.skipIf(!python)('shows a flight with the switch: none in the fight, the pause left, the switch\'s own lines, and both side by side', () => {
    const out = run(tidybill, { 'before.log': asBefore, 'with.log': withIt });
    const mine = out.slice(out.indexOf('with.log'));
    expect(mine).toContain('asked for behind a pause: 1 times, 0 of them in the fight; pauses left untaken (tc.Speed.TidyBattle): 1');
    expect(mine).toMatch(/17\.3 s +the engine's own clear-out is held off while the battle stands/);
    expect(mine).toMatch(/204\.0 s +the engine's own clear-out is let go again/);
    expect(mine).toContain('IN THE FIGHT: 0 clear-outs seen, 0 ms in all, the worst 0 ms, the longest stop with one in it 0 ms');
    expect(mine).toMatch(/204\.1 s +battle +194 s +frame +230 ms, the clear-out +210\.0 +after/);
    expect(out).toContain('side by side (clear-outs in the fight):');
    expect(out).toMatch(/before\.log +2 +250 +229 +513 +1 +0 +as before/);
    expect(out).toMatch(/with\.log +0 +0 +0 +0 +0 +1 +tc\.Speed\.TidyBattle spoke/);
  });

  it.skipIf(!python)('says so of a file that is no game log, and of one that is not there', () => {
    const out = run(tidybill, { 'notes.txt': 'no stamps here' });
    expect(out).toContain('notes.txt: no stamped lines, not a game log');
    const none = spawnSync(python, ['-I', tidybill, '/nowhere/at-all.log'], { encoding: 'utf8' });
    expect(String(none.stdout)).toContain('/nowhere/at-all.log: not there');
  });
});

describe('the table left alone while it is put away under an air or a sea battle (tc.Speed.HoldAway)', () => {
  const update = between(table, 'void ACampaignMapActor::UpdateForCamera(float CameraDistance, float CameraYaw, const FVector& CameraFocus)', 'THEATER_SPEED_SCOPE(MapUpdate);');
  const away = between(tableHead, 'void SetPutAway(bool', 'void HoldUpdates(bool bHold)');

  it('keeps the view asked, then leaves the work: after a land battle\'s own hold, before anything is worked out', () => {
    const kept = update.indexOf('bViewAsked = true;');
    const held = update.indexOf('if (bUpdatesHeld)');
    const left = update.indexOf('if (bAwayForBattle && TheaterSpeed::HoldAway())');
    expect(kept).toBeGreaterThan(0);
    expect(held).toBeGreaterThan(kept);
    expect(left).toBeGreaterThan(held);
    expect(update.slice(left)).toMatch(/\{\s*bLeftAway = true;\s*return;\s*\}\s*$/);
    expect(table.split('bLeftAway = true;').length - 1).toBe(1);
  });

  it('does the work once as the table is brought back, with the last view asked, unless a land battle holds it', () => {
    expect(away).toContain('if (bLeftAway)');
    const back = away.slice(away.indexOf('if (bLeftAway)'));
    expect(back).toMatch(/bLeftAway = false;\s*if \(bViewAsked && !bUpdatesHeld\)\s*\{\s*UpdateForCamera\(LastAskedDistance, LastAskedYaw, LastAskedFocus\);/);
    // (the same words a land battle's release has used since November)
    expect(between(tableHead, 'void HoldUpdates(bool bHold)', 'void SetHandLamp(')).toContain('UpdateForCamera(LastAskedDistance, LastAskedYaw, LastAskedFocus);');
    expect(tableHead).toContain('bool bLeftAway = false;');
  });

  it('is off as it comes: the accessor is the switch and nothing else', () => {
    expect(between(speed, '\tbool HoldAway()\n\t{', '\tdouble PictureShare()').replace(/\s+/g, ' ').trim()).toBe('bool HoldAway() { return CVarHoldAway.GetValueOnGameThread() != 0; }');
    expect(head).toContain('bool HoldAway();');
  });
});

describe('men and ships sized by the pixels the picture is drawn in (tc.Speed.PictureSizes)', () => {
  const share = between(speed, '\tdouble PictureShare()\n\t{', '\tint32 WarmTell()');

  it('gives 1, the window\'s own measure, unless the switch is on AND the window is filled from a smaller picture', () => {
    expect(share.replace(/\s+/g, ' ')).toContain('if (CVarPictureSizes.GetValueOnGameThread() == 0) { return 1.0; }');
    expect(share).toContain('FindConsoleVariable(TEXT("r.SecondaryScreenPercentage.GameViewport"))');
    expect(share).toContain('return Hundredths > 0.0 && Hundredths < 100.0 ? FMath::Clamp(Hundredths / 100.0, 0.4, 1.0) : 1.0;');
    expect(head).toContain('double PictureShare();');
  });

  it('moves a man\'s two finer marks only, and takes no share but one under 1', () => {
    expect(pack).toContain('inline int LevelOf(double Pixels, int Now, double Fine = 1.0)');
    expect(pack).toContain('const double Drawn = Pixels * (Fine > 0.0 && Fine < 1.0 ? Fine : 1.0);');
    expect(pack).toContain('if ((L < 2 ? Drawn : Pixels) > Mark) break;');
    expect(pack).toContain('static constexpr double From[3] = { 460.0, 150.0, 50.0 };');
  });

  it('is handed to the men each frame before any is placed, under a name that shadows nothing', () => {
    const draw = between(battle, 'void ALandBattle::DrawMen(const FVector& EyeWorld)', '\n}\n');
    const set = draw.indexOf('Cloth->SetDrawnShare(TheaterSpeed::PictureShare());');
    expect(set).toBeGreaterThan(draw.indexOf('const double ClothLines = '));
    expect(draw.indexOf('Cloth->Place(')).toBeGreaterThan(set);
    expect(cloth).toContain('const int32 Level = LandClothPack::LevelOf(Pixels, M.Level, DrawnShare);');
    expect(clothHead).toContain('void SetDrawnShare(double InShare) { DrawnShare = InShare > 0.0 && InShare < 1.0 ? InShare : 1.0; }');
    expect(clothHead).toContain('double DrawnShare = 1.0;');
    // (FLandCloth::Place's file has a local called Fine: a member of that name fails the Mac's build, -Wshadow -Werror)
    expect(clothHead).not.toMatch(/\bdouble Fine\b/);
    expect(cloth).toMatch(/\bFine\b/);
  });

  it('moves a ship\'s middle limit only, never past where her nearest form is fetched', () => {
    const fine = between(stage, 'void AAirStage::ShowFine()', 'for (const ShipFineCore::Seen& Her : Seen)');
    expect(fine).toContain('ShipFineCore::Limits LimitsNow = FineLimits;');
    expect(fine).toContain('const double DrawnShare = TheaterSpeed::PictureShare();');
    expect(fine).toContain('if (DrawnShare < 1.0 && FineLimits.MidFrom > 0.0)');
    expect(fine).toContain('LimitsNow.MidFrom = FMath::Min(FineLimits.MidFrom / DrawnShare, 0.9 * FineLimits.NearFetch);');
    expect(fine).toContain('LimitsNow.MidKeep = LimitsNow.MidFrom * FineLimits.MidKeep / FineLimits.MidFrom;');
    expect(fine).toContain('ShipFineCore::Choose(Seen, LimitsNow);');
    expect(fine).not.toMatch(/LimitsNow\.Near(From|Keep|Fetch|Most) =/);
    expect(stage).toContain('#include "Campaign/TheaterSpeed.h"');
  });

  it.skipIf(!compiler)('holds its arithmetic against the game\'s own headers: nothing changes at 1, only the finer forms at a half', () => {
    const dir: string = mkdtempSync(join(tmpdir(), 'speed-sizes-'));
    const built = spawnSync(compiler, ['-std=c++20', '-Wall', '-Wextra', '-Wshadow', '-Werror', '-I', source, `${tools}/sizes_check.cpp`,
      `${source}/Battle/ShipFineCore.cpp`, `${source}/Battle/ShipPaintCore.cpp`, '-o', join(dir, 'sizes_check')], { encoding: 'utf8' });
    expect(built.status, String(built.stderr).slice(0, 2000)).toBe(0);
    const ran = spawnSync(join(dir, 'sizes_check'), [], { encoding: 'utf8' });
    expect(ran.status, String(ran.stdout).slice(0, 2000)).toBe(0);
    const out = String(ran.stdout);
    expect(out).toContain('all right (0)');
    expect(out).toContain('share 1.00: middle from 170, kept to 135 (window pixels); nearest from 600');
    expect(out).toContain('share 0.50: middle from 340, kept to 270 (window pixels); nearest from 600');
    expect(out).not.toContain('FAIL');
  }, 120000);
});

describe('the reader that sets his own window beside the test window (ownside.py)', () => {
  const flight = (window: string, drawn: string, chip: number, men: string): string => {
    const lines = [
      line(0, `Window: the screen is 2940 by 1880 and the game's window ${window}`),
      line(0.1, `Window: ${window} pixels, 2.0 to a point; the map is drawn at ${drawn} and filled out to the window by Unreal's upscaler`),
      line(1, 'Speed: the machine: heat nominal (1 of 4)'),
      five(5, 60.0, 9.0), // (on the table: not the battle's)
      line(10, 'Land battle: the field is laid'),
    ];
    for (let t = 15; t <= 70; t += 5) {
      lines.push(five(t, t < 40 ? 59.0 : 50.0, t < 40 ? chip : chip + 4));
    }
    lines.push(line(41, `Land battle: dressed men a frame, near to far: ${men}; bones sent for 141 lines in 24 runs`));
    lines.push(line(51, `Land battle: dressed men a frame, near to far: ${men}; bones sent for 150 lines in 26 runs`));
    lines.push(line(72, 'Land battle: ended at 60 s'));
    lines.push(five(75, 60.0, 9.0)); // (behind the battle: not counted)
    return lines.join('\n');
  };

  it.skipIf(!python)('prints each window, the battle by half minutes in two columns, and the difference of the chip', () => {
    const out = run(ownside, { 'own.log': flight('2881 by 1786', '1072 by 665', 17.0, '2, 14, 60, 400'), 'test.log': flight('1441 by 878', '1081 by 659', 14.0, '0, 1, 8, 467') });
    expect(out).toContain('window: the screen is 2940 by 1880 and the game\'s window 2881 by 1786');
    expect(out).toContain('window: 1441 by 878 pixels, 2.0 to a point; the map is drawn at 1081 by 659');
    expect(out).toContain('the picture\'s size changed 0 times (tc.Speed.Size); heat levels met 1; no timed turns in it');
    expect(out).toMatch(/ 0-30 +s + 59\.0 +17\.0 + 59\.0 +14\.0/);
    expect(out).toMatch(/ 30-60 +s + 50\.0 +21\.0 + 50\.0 +18\.0/);
    expect(out).toContain('the whole fight, own.log: 53.8 frames a second, the chip 19.3 ms a frame, the game thread 9.5; 5 of 12 five-second lines at 58 or over');
    expect(out).toContain('the first against the second: the chip +3.0 ms a frame, +0.0 frames a second');
    expect(out).not.toContain('under 2 ms');
    expect(out).toContain('own.log: the dressed men a frame, near to far, over 2 lines of the log: 2.0, 14.0, 60.0, 400.0; the most in one line at the two finer sizes 16, at the third 60');
    expect(out).toContain('test.log: the dressed men a frame, near to far, over 2 lines of the log: 0.0, 1.0, 8.0, 467.0; the most in one line at the two finer sizes 1, at the third 8');
  });

  it.skipIf(!python)('says that a small difference is the Mac\'s heat, and reads one flight alone', () => {
    const two = run(ownside, { 'own.log': flight('2881 by 1786', '1072 by 665', 15.0, '0, 0, 0, 500'), 'test.log': flight('1441 by 878', '1081 by 659', 14.0, '0, 0, 0, 500') });
    expect(two).toContain('the chip +1.0 ms a frame, +0.0 frames a second (under 2 ms: within what the Mac\'s heat alone does between two launches)');
    const one = run(ownside, { 'own.log': flight('2881 by 1786', '1072 by 665', 15.0, '0, 0, 0, 500') });
    expect(one).toContain('the whole fight, own.log:');
    expect(one).not.toContain('the first against the second');
  });

  it.skipIf(!python)('says of a flight with timed turns that its lines hold every setting\'s frames, and repeats the game\'s own sums', () => {
    const turns = flight('2881 by 1786', '1072 by 665', 17.0, '1, 6, 40, 300') + '\n' + [
      line(73, 'Whole look timing: 2 settings read: base, sizes'),
      line(74, 'Whole look timing: THE WHOLE BATTLE, 31 windows a setting: base 19.84 ms a frame, sizes 19.61 (-0.23)'),
    ].join('\n');
    const out = run(ownside, { 'film.log': turns });
    expect(out).toContain('TIMED TURNS IN IT: its lines hold every setting\'s frames');
    expect(out).toContain('film.log: THE WHOLE BATTLE, 31 windows a setting: base 19.84 ms a frame, sizes 19.61 (-0.23)');
  });

  it('only reads', () => {
    const reader: string = readFileSync(ownside, 'utf8');
    expect(reader).toContain('Nothing is written; it only reads.');
    expect(reader).not.toMatch(/open\([^)]*['"][wa]['"]/);
  });
});

describe('the pieces in the Mac\'s list (speed-own-nor, speed-ownfilm-vin)', () => {
  const names = night.match(/^\[ \$# -gt 0 \] \|\| set -- (.+)$/m)![1].split(' ');
  const own = between(night, '\nown() {', '\nownfilm() {');
  const film = between(night, '\nownfilm() {', '# tc.Speed.StraightMesh: the opening made with it');

  it('fly where they are worth most: his window right after the test window\'s Normandy, the stills after the film', () => {
    expect(names[names.indexOf('speed-wired-nor') + 1]).toBe('speed-own-nor');
    expect(names[names.indexOf('speed-film-vin') + 1]).toBe('speed-ownfilm-vin');
    expect(night).toMatch(/^#   speed-own-nor +8 min +A LAND BATTLE IN BRIAN'S OWN WINDOW, for the first time/m);
    expect(night).toMatch(/^#   speed-ownfilm-vin +6 min +tc\.Speed\.PictureSizes PRICED AND SHOWN, in his own window/m);
  });

  it('leave themselves out of a game that has not got the switches', () => {
    expect(night).toContain('  speed-own-nor) if has "tc.Speed.TidyBattle" Campaign/TheaterSpeed.cpp; then once "$NOW$n" own "$n"; else out "$n" "this game has no tc.Speed.TidyBattle yet"; fi;;');
    const piece = between(night, '  speed-ownfilm-vin) ', ';;');
    expect(piece).toContain('if ! has "tc.Speed.PictureSizes" Campaign/TheaterSpeed.cpp; then out "$n" "this game has no tc.Speed.PictureSizes yet"');
    expect(piece).toContain('once "$NOW$n" ownfilm "$n"');
  });

  it('fly Normandy live with the Play icon\'s own words, the walk pressed in code, the clear-out switch as it would ship', () => {
    expect(own).toContain('fly "$D/tool/timed.sh" "$n" 660 plain -TheaterLandLive=normandy-1944 "-TheaterLandScript={OUT}" -TheaterSet=tc.Speed.TidyBattle=1; c=$?');
    expect(own).not.toContain(' take ');
    expect(own).not.toContain('-unattended');
    expect(own).not.toContain('-TheaterWindow');
    // (it says so if the launch helper gave the test window after all)
    expect(own).toContain('grep -a -q "Window: 1441 by 878" "$O/own/$n.log" && echo "    $n: THIS FLEW IN THE TEST WINDOW, not his own');
  });

  it('set it beside the wired piece\'s flight of the same battle, wherever this night left that log, and read its clear-outs', () => {
    expect(own).toContain('for f in "$O/wired/speed-wired-nor.log" "$D/speed/wired/speed-wired-nor.log" "$D/logs/${NOW}speed-wired-nor.log" "$D/logs/speed-wired-nor.log"; do');
    expect(own).toContain('python3 -I "$b" "$O/own/$n.log" ${other:+"$other"}');
    expect(own).toContain('python3 -I "$t" "$O/own/$n.log"');
    expect(own).toContain('no test-window flight of Normandy among this night\'s logs');
  });

  it('turn the sizes inside one launch of the film in his window, held three times for a still under each setting', () => {
    expect(film).toContain('fly "$D/tool/timed.sh" "$n" 300 plain "-TheaterLandTicket=$T/land_fix/scenes/vinnitsa.json" -TheaterLandSide=none -TheaterSet=tc.Speed.TidyBattle=1 '
      + '"-TheaterLookTime=base|sizes:tc.Speed.PictureSizes=1" -TheaterLookTimeSettle=2.5 -TheaterLookTimeMeasure=2 -TheaterLookTimeHold=30,80,130 "-TheaterLookTimeStills=$O/ownpairs"; c=$?');
    expect(film).toContain('THIS FLEW IN THE TEST WINDOW, where the switch does nothing');
    expect(film).toContain('NONE AT ALL, so the turns say nothing of the men');
    expect(film).toContain('stills of 6 in ownpairs');
  });

  it('keep the list whole: forty-one names, each once', () => {
    expect(names).toHaveLength(41);
    expect(new Set(names).size).toBe(41);
    expect(night).toContain('forty-one pieces');
    expect(night).toContain('about 205 minutes in all');
  });
});
