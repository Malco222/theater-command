// What the trade deals cost the campaign map's frames: a reader for any log of the game (25 December 2026).
// tc.Speed.BargainsAhead asks the rules for the map's look at the bargains together with an order, so the frame that
// shows the war again finds it answered; and the trade lanes laid again as the eye moves have two inner jobs timed
// since then (BargainGround, BargainSections). Tools/speed_night/bargainbill.py reads both from the game's own speed
// lines, in a test flight's log or a sitting Brian played himself, and sets a launch with the switch beside one
// without. Held here: what it tells of made-up logs, that the test's own looks are counted apart, and that every line
// it reads is still written by the game's sources in those words. Nothing here judges a flight.
// @ts-ignore (node's own modules: the test reads the game's sources and runs the Mac's Python tool)
import { spawnSync } from 'node:child_process';
// @ts-ignore
import { mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join } from 'node:path';
// @ts-ignore
import { gzipSync } from 'node:zlib';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand';
const source = `${root}/Source/TheaterCommand`;
const tool = `${root}/Tools/speed_night/bargainbill.py`;
const reader: string = readFileSync(tool, 'utf8');
const python: string = String(spawnSync('sh', ['-c', 'command -v python3'], { encoding: 'utf8' }).stdout).trim();

const two = (n: number): string => String(n).padStart(2, '0');
let frameNo = 0;
// (a log line stamped t seconds after 03:10:00)
function line(t: number, text: string, from = 'LogTheater: Display: '): string {
  const d = new Date(Date.UTC(2026, 11, 25, 3, 10, 0) + Math.round(t * 1000));
  frameNo += 1;
  return `[${d.getUTCFullYear()}.${two(d.getUTCMonth() + 1)}.${two(d.getUTCDate())}-${two(d.getUTCHours())}.${two(d.getUTCMinutes())}.${two(d.getUTCSeconds())}:`
    + `${String(d.getUTCMilliseconds()).padStart(3, '0')}][${String(frameNo % 1000).padStart(3, ' ')}]${from}${text}`;
}
const long = (t: number, ms: number, jobs: string, look = false): string => line(t,
  `Speed: a long frame, ${ms} ms (game ${ms - 20}.0, draw 9.0, graphics chip 11.0 ms)${look ? " [beside the step player's look]" : ''}; `
  + `its jobs in ms (inner jobs counted in their outer ones too): ${jobs}`);
const calls = (t: number, asked: number, memo: number, each: number, worst: number): string => line(t,
  `Speed: rules calls: stands 4 (2 from memo) 1.2 ms each, worst 3.0; bargainsLook ${asked} (${memo} from memo) ${each.toFixed(1)} ms each, worst ${worst.toFixed(1)}; reach 9 (0 from memo) 0.4 ms each, worst 0.9`);
const took = (t: number, ms: number): string => line(t, `Speed: the rules took ${ms.toFixed(1)} ms over bargainsLook`);
const aheadMonth = (t: number, ms: number): string => line(t, `Speed: the bargains' look was asked ahead with endMonth, in ${ms.toFixed(1)} ms of the press's own frame (tc.Speed.BargainsAhead)`);
const laidOnce = (t: number, points: number, ground: number, sections: number, all: number): string => line(t,
  `Speed: the trade lanes were laid at once, ${points} points: the ground ${ground.toFixed(1)} ms, the sections ${sections.toFixed(1)} ms, ${all.toFixed(1)} ms in all`);
const laidOver = (t: number, frames: number, points: number, ground: number, sections: number, budget: number): string => line(t,
  `Speed: the trade lanes were laid again over ${frames} frames, ${points} points: the ground ${ground.toFixed(1)} ms, the sections ${sections.toFixed(1)} ms (tc.Speed.LanesSpread ${budget.toFixed(1)} ms a frame)`);
const aheadOrder = (t: number, order: string, ms: number): string => line(t, `Speed: the bargains' look was asked ahead with ${order}, in ${ms.toFixed(1)} ms on the rules' own thread (tc.Speed.BargainsAhead)`);

function run(logs: Record<string, string | Uint8Array>): string {
  const dir: string = mkdtempSync(join(tmpdir(), 'speed-bargain-bill-'));
  const paths = Object.keys(logs).map((name: string) => {
    const body = logs[name];
    writeFileSync(join(dir, name), typeof body === 'string' ? body + '\n' : body);
    return join(dir, name);
  });
  const done = spawnSync(python, ['-I', tool, ...paths], { encoding: 'utf8' });
  expect(done.status, String(done.stderr)).toBe(0);
  return String(done.stdout);
}

// A launch without the switch, as the Mac's logs of 23 and 24 December read: the look is asked in the frame that
// shows the war again after a month's end (37.9 ms of a 212 ms frame) and after two marches, and the lanes are laid
// again twice as the eye climbs.
const without = [
  line(0, 'Command Line: -TheaterSpeedLog -TheaterSteps=month.steps', 'LogInit: '),
  took(1.0, 37.9),
  long(1.1, 212, 'Slate 2.0, ShowWarRest 188.0, BargainShow 37.9'),
  long(5.0, 41, 'Slate 2.0, ShowWarRest 30.5, BargainShow 6.0'),
  long(9.0, 39, 'Slate 2.0, ShowWarRest 28.0, BargainShow 5.0', true),
  long(12.0, 44, 'Slate 2.0, BargainLayer 22.0, BargainMeshes 20.0, BargainGround 14.0, BargainSections 4.0'),
  long(14.0, 40, 'Slate 2.0, BargainLayer 18.0, BargainMeshes 16.0, BargainGround 10.0, BargainSections 4.0'),
  long(16.0, 38, 'none of the timed jobs'),
  // (every laying has a line, in a long frame or not: three as the eye climbed)
  laidOnce(12.0, 98000, 14.0, 4.0, 20.0),
  laidOnce(14.0, 96000, 10.0, 4.0, 16.0),
  laidOnce(15.0, 40000, 5.0, 1.5, 7.3),
  calls(20, 6, 1, 8.0, 37.9),
  calls(50, 2, 0, 5.0, 6.0),
].join('\n');
// The same steps with the switch: the look goes with the month's end and with each march, and the frame after finds
// it kept.
const withIt = [
  line(0, 'Command Line: -TheaterSpeedLog -TheaterSteps=month.steps -TheaterSet=tc.Speed.BargainsAhead=1', 'LogInit: '),
  aheadMonth(1.0, 36.2),
  took(1.0, 36.2),
  long(1.1, 176, 'Slate 2.0, ShowWarRest 150.0, BargainShow 1.1'),
  aheadOrder(4.9, 'move', 4.1),
  aheadOrder(8.9, 'move', 5.3),
  calls(20, 8, 4, 6.0, 36.2),
  // (and with tc.Speed.LanesSpread=3 beside it the same three layings went over frames)
  laidOver(12.1, 6, 98000, 14.6, 4.1, 3),
  laidOver(14.1, 5, 96000, 10.4, 3.9, 3),
  laidOver(15.1, 2, 40000, 5.2, 1.4, 3),
].join('\n');

describe('the trade deals in the campaign map\'s frames, on made-up logs (bargainbill.py)', () => {
  it.skipIf(!python)('tells a launch without the switch: the look\'s frames, how often it was asked, the lanes\' shares', () => {
    const out = run({ 'without.log': without });
    expect(out).toContain('tc.Speed.BargainsAhead: off (no look asked ahead)');
    expect(out).toContain('long frames in all: 6');
    // (the frame beside the step player's look is counted apart)
    expect(out).toContain("THE LOOK: 2 long frames name BargainShow (and 1 more beside the test's own looks): 43.9 ms of them in all, 21.9 on average, 37.9 at worst.");
    expect(out).toContain('03:10:01  BargainShow 37.9 ms in a frame of 212 ms (the frame that shows the war again)');
    // (two windows of the rules' calls summed: 8 calls, 1 found kept, 6 x 8.0 + 2 x 5.0 ms)
    expect(out).toContain('the rules were asked for the look 7 times and it was found kept 1 times; the asking took 58 ms in all, 37.9 at worst.');
    expect(out).toContain('asked in over 15 ms: 1 times (37.9 ms).');
    expect(out).toContain("THE LANES: 2 long frames name BargainMeshes (and 0 more beside the test's own looks): 18.0 ms on average, 20.0 at worst.");
    expect(out).toContain('in the 2 of them with the inner jobs: the ground 67% (12.0 ms a frame), the sections 22% (4.0 ms), the rest, the plain geometry, 11% (2.0 ms).');
    expect(out).toContain('laid at once 3 times, 78000 points on average (98000 at most): the ground 9.7 ms on average, the sections 3.2; one frame held 14.4 ms on average, 20.0 at worst (03:10:12).');
    expect(out).not.toContain('LAID OVER FRAMES');
    expect(out).not.toContain('SIDE BY SIDE');
  });

  it.skipIf(!python)('sets a launch with the switch beside one without', () => {
    const out = run({ 'without.log': without, 'with.log': withIt });
    expect(out).toContain('tc.Speed.BargainsAhead: ON (the look was asked ahead 3 times)');
    expect(out).toContain("asked ahead with endMonth, in the press's own frame: 1 times, 36.2 ms on average, 36.2 at worst.");
    expect(out).toContain("asked ahead with move, on the rules' own thread: 2 times, 4.7 ms on average, 5.3 at worst.");
    expect(out).toContain('THE LANES: no long frame names BargainMeshes.');
    expect(out).toContain('SIDE BY SIDE');
    expect(out).toContain('LAID OVER FRAMES 3 times (tc.Speed.LanesSpread 3 ms a frame), 78000 points on average (98000 at most): 4.3 frames on average, 6 at most; the ground 10.1 ms on average in all;');
    expect(out).toContain("the frame that made the sections held 3.1 ms of them on average, 4.1 at worst (03:10:12): that, and a frame's share of the ground, is what one frame still holds.");
    // (the foot: the most one frame held of a laying, 20.0 ms at once, 4.1 + 3 over frames)
    expect(out).toMatch(/without\.log\s+off\s+2\s+43\.9\s+37\.9\s+7\s+1\s+2\s+3\s+0\s+20\.0\n/);
    expect(out).toMatch(/with\.log\s+ON\s+1\s+1\.1\s+1\.1\s+4\s+4\s+0\s+0\s+3\s+7\.1\n/);
  });

  it.skipIf(!python)('says so where the switch was asked for and nothing was asked ahead, reads a packed log, and an older build\'s lanes', () => {
    const asked = [
      line(0, 'Command Line: -TheaterSpeedLog -TheaterSet=tc.Speed.SkyOnce=1,tc.Speed.BargainsAhead=1', 'LogInit: '),
      long(12.0, 44, 'Slate 2.0, BargainLayer 22.0, BargainMeshes 20.0'),
    ].join('\n');
    const out = run({ 'asked.log.gz': gzipSync(asked + '\n') });
    expect(out).toContain('asked for on the command line, but no look was asked ahead: is the switch in this build?');
    expect(out).toContain('THE LOOK: no long frame names BargainShow.');
    expect(out).toContain('no "rules calls" line names bargainsLook');
    expect(out).toContain('no frame names BargainGround or BargainSections: a build from before 25 December.');
    expect(out).toContain("no line on a laying: a build from before the lanes' own lines (25 December, later).");
    // (a word that sets it to 0 is no asking)
    const zero = run({ 'zero.log': line(0, 'Command Line: -TheaterSet=tc.Speed.BargainsAhead=0', 'LogInit: ') });
    expect(zero).toContain('tc.Speed.BargainsAhead: off (no look asked ahead)');
  });

  it.skipIf(!python)('prints its own page when given no log', () => {
    const done = spawnSync(python, ['-I', tool], { encoding: 'utf8' });
    expect(done.status).toBe(2);
    expect(String(done.stdout)).toContain('bargainbill.py: what the trade deals (the bargains) cost');
  });
});

describe('every line the reader reads is still written by the game in those words', () => {
  const speed: string = readFileSync(`${source}/Campaign/TheaterSpeed.cpp`, 'utf8');
  const session: string = readFileSync(`${source}/Campaign/CampaignSession.cpp`, 'utf8');
  const layer: string = readFileSync(`${source}/Campaign/BargainLayer.cpp`, 'utf8');
  const controller: string = readFileSync(`${source}/Campaign/CampaignPlayerController.cpp`, 'utf8');

  it('the long frame and its jobs, the rules\' calls and the slow call', () => {
    expect(speed).toContain('TEXT("Speed: a long frame, %.0f ms (game %.1f, draw %.1f, graphics chip %.1f ms)%s; its jobs in ms (inner jobs counted in their outer ones too): %s")');
    expect(speed).toContain(`TEXT(" [beside the step player's look]")`);
    expect(speed).toContain('FString::Printf(TEXT("%s%s %.1f"), Jobs.IsEmpty() ? TEXT("") : TEXT(", "), *Slot->Name, Ms(Slot->Frame))');
    expect(speed).toContain('TEXT("Speed: rules calls: %s")');
    expect(speed).toContain('TEXT("%s%s %d (%d from memo) %.1f ms each, worst %.1f")');
    expect(speed).toContain('TEXT("Speed: the rules took %.1f ms over %s")');
    expect(reader).toContain("BESIDE = \"[beside the step player's look]\"");
    expect(reader).toContain("its jobs in ms \\(inner jobs counted in their outer ones too\\): ");
    expect(reader).toContain('Speed: rules calls: ');
    expect(reader).toContain('bargainsLook (\\d+) \\((\\d+) from memo\\) ([\\d.]+) ms each, worst ([\\d.]+)');
    expect(reader).toContain('Speed: the rules took ([\\d.]+) ms over bargainsLook');
  });

  it('the look asked ahead, on the rules\' own thread and in the press\'s own frame', () => {
    expect(session).toContain(`TEXT("Speed: the bargains' look was asked ahead with %s, in %.1f ms on the rules' own thread (tc.Speed.BargainsAhead)")`);
    expect(session).toContain(`TEXT("Speed: the bargains' look was asked ahead with endMonth, in %.1f ms of the press's own frame (tc.Speed.BargainsAhead)")`);
    expect(reader).toContain(`Speed: the bargains' look was asked ahead with (\\w+), in ([\\d.]+) ms (on the rules' own thread|of the press's own frame)`);
    // (the game counts a look asked ahead as asked, not as found kept: the reader's page says so)
    expect(session).toMatch(/for \(FAside::FKept& Kept : Job->Kept\)\s*\{\s*TheaterSpeed::NoteRulesCall\(Kept\.Function, Kept\.Seconds, false\);/);
    expect(reader).toContain("A look asked ahead is counted by the game as asked, and the map's own asking after it as found kept.");
  });

  it('a laying of the lanes, at once and over frames', () => {
    expect(layer).toContain('TEXT("Speed: the trade lanes were laid at once, %d points: the ground %.1f ms, the sections %.1f ms, %.1f ms in all")');
    expect(layer).toContain('TEXT("Speed: the trade lanes were laid again over %d frames, %d points: the ground %.1f ms, the sections %.1f ms (tc.Speed.LanesSpread %.1f ms a frame)")');
    expect(reader).toContain('Speed: the trade lanes were laid at once, (\\d+) points: the ground ([\\d.]+) ms, the sections ([\\d.]+) ms, ([\\d.]+) ms in all');
    expect(reader).toContain('Speed: the trade lanes were laid again over (\\d+) frames, (\\d+) points: the ground ([\\d.]+) ms, the sections ([\\d.]+) ms \\(tc\\.Speed\\.LanesSpread ([\\d.]+) ms a frame\\)');
    // (told only while the speed log is on)
    expect(layer).toMatch(/void TellLaid\(const FState& S, int32 Frames, double Began\)\s*\{\s*if \(!TheaterSpeed::IsLogging\(\)\)\s*\{\s*return;/);
  });

  it('the jobs by their names', () => {
    expect(layer).toContain('THEATER_SPEED_SCOPE(BargainShow);');
    expect(layer).toContain('THEATER_SPEED_SCOPE(BargainMeshes);');
    expect(layer).toContain('THEATER_SPEED_SCOPE(BargainGround);');
    expect(layer).toContain('THEATER_SPEED_SCOPE(BargainSections);');
    expect(controller).toContain('THEATER_SPEED_SCOPE(ShowWarRest);');
    for (const name of ['BargainShow', 'BargainMeshes', 'BargainGround', 'BargainSections', 'ShowWarRest']) {
      expect(reader, name).toContain(`'${name}'`);
    }
  });

  it('is plain Python that writes nothing and starts nothing', () => {
    expect(reader.startsWith('#!/usr/bin/env python3\n')).toBe(true);
    expect(reader).not.toMatch(/\bopen\([^)]*['"][wa]b?['"]/);
    expect(reader).not.toMatch(/\bimport (os|subprocess|shutil|socket|urllib)\b/);
    expect(reader).not.toMatch(/\b(os\.system|subprocess|exec|eval)\(/);
  });
});
