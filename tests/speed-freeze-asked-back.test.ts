// The freeze at a land fight's start, asked back on purpose (speed thread, 25 December 2026). In the night of 24 to 25
// December neither freeze flight on the MacBook Air froze, with the cure or without it. The first fallen tree was the same
// work as on the 24th by the engine's own bill (9 shaders, 8 pipelines, 61,000 copies laid again) and took 23 ms, not 991.
// What differed was the disk: on the 24th the engine's cache store refused every write (under 2 GiB free), so no launch
// could keep what it had prepared. So a test of the cure needs a Mac that has kept nothing, on purpose. Held here:
// - the speed log says when the engine is at work on shaders (two lines, Campaign/ShaderSpell.h), and pipes.py reads them;
// - eight pieces of night-speed.sh, flown BY NAME ONLY: the same launch twice (speed-pipes2-vin), three in a colour format
//   the Mac never drew in (new pipelines only), and two pairs with the engine's stores of compiled shaders switched off;
// - a cold flight says itself whether it was cold, since what the launch words do was never read in the engine's source.
// @ts-ignore (node's own modules: the test reads the script from the tree and runs two of its functions with bash)
import { spawnSync } from 'node:child_process';
// @ts-ignore
import { mkdirSync, mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

const night: string = readFileSync('unreal/TheaterCommand/Tools/speed_night/night-speed.sh', 'utf8');
const lines: string[] = night.split('\n');
const speed: string = readFileSync('unreal/TheaterCommand/Source/TheaterCommand/Campaign/TheaterSpeed.cpp', 'utf8');
const spell: string = readFileSync('unreal/TheaterCommand/Source/TheaterCommand/Campaign/ShaderSpell.h', 'utf8');
const pipes: string = readFileSync('unreal/TheaterCommand/Tools/speed_night/pipes.py', 'utf8');
const rules: string = readFileSync('unreal/TheaterCommand/Tools/speed/speed_rules_test.cpp', 'utf8');
const line = (start: string): string => lines.find((l: string) => l.startsWith(start)) ?? '';
const count = (text: string, piece: string): number => text.split(piece).length - 1;
/** A function of the script, from its first line to the line that ends it. */
function body(name: string, last: string): string {
  const at = lines.findIndex((l: string) => l.startsWith(`${name}() {`));
  const end = lines.findIndex((l: string, k: number) => k >= at && l.endsWith(last));
  expect(at).toBeGreaterThan(-1);
  expect(end).toBeGreaterThanOrEqual(at);
  return lines.slice(at, end + 1).join('\n');
}
const NAMES: string[] = ['speed-pipes2-vin', 'speed-coldpipes-vin', 'speed-coldwarm-vin', 'speed-coldagain-vin',
  'speed-coldjobs-vin', 'speed-coldjobswarm-vin', 'speed-coldall-vin', 'speed-coldallwarm-vin'];

describe('the speed log\'s two lines on the engine\'s work on shaders', () => {
  it('are written from the engine\'s own count of shader jobs, each frame, by a rule kept in a plain header', () => {
    expect(speed).toContain('#include "Campaign/ShaderSpell.h"');
    expect(speed).toContain('#include "ShaderCompiler.h"');
    expect(count(speed, 'GShaderCompilingManager ? GShaderCompilingManager->GetNumRemainingJobs() : 0')).toBe(1);
    expect(count(speed, 'ShaderJobs.Frame(JobsNow, DeltaSeconds)')).toBe(1);
    expect(spell).toContain('static constexpr int QuietFrames = 30;');
    expect(spell).not.toMatch(/#include\s+"(CoreMinimal|Engine)/);
    expect(rules).toContain('#include "Campaign/ShaderSpell.h"');
  });

  it('are read by pipes.py word for word', () => {
    const began = /TEXT\("(Speed: shader jobs under way, %d as of this frame[^"]*)"\)/.exec(speed);
    const done = /TEXT\("(Speed: shader jobs done: [^"]*)"\)/.exec(speed);
    expect(began).not.toBeNull();
    expect(done).not.toBeNull();
    const fill = (format: string): string => format.replace(/%\.2f/g, '0.75').replace(/%\.0f/g, '230').replace(/%d/g, '7');
    const pattern = (name: string): RegExp => {
      const found = new RegExp(`${name} = re\\.compile\\(r"(.*)"\\)`).exec(pipes);
      expect(found).not.toBeNull();
      return new RegExp((found as RegExpExecArray)[1]);
    };
    const first = pattern('JOBS_BEGAN').exec(fill((began as RegExpExecArray)[1]));
    const last = pattern('JOBS_DONE').exec(fill((done as RegExpExecArray)[1]));
    expect(first?.[1]).toBe('7');
    expect(last?.slice(1, 7)).toEqual(['7', '0.75', '7', '230', '7', '7']);
  });
});

describe('the freeze asked back: the pieces', () => {
  it('fly by name only: the night\'s own list is as it was', () => {
    const list: string[] = line('[ $# -gt 0 ] || set -- ').replace('[ $# -gt 0 ] || set -- ', '').trim().split(/\s+/);
    expect(list).toHaveLength(46);
    for (const name of NAMES) expect(list).not.toContain(name);
    expect(list).toContain('speed-pipes-vin');
    expect(night).toContain('#   speed-pipes2-vin  5 min  BY NAME ONLY');
    expect(night).toContain('#   speed-coldpipes-vin, speed-coldwarm-vin, speed-coldagain-vin  5 min each  BY NAME ONLY');
    expect(night).toContain('#   speed-coldjobs-vin, speed-coldjobswarm-vin  about 8 min each, 25 at most  BY NAME ONLY');
    expect(night).toContain('#   speed-coldall-vin, speed-coldallwarm-vin  perhaps half an hour each, 45 min at most  BY NAME ONLY');
  });

  it('the second launch is the first word for word, and is set beside it', () => {
    const one = line('  speed-pipes-vin) ');
    const two = line('  speed-pipes2-vin) ');
    const words = 'once "$NOW$n" pipes "$n" "-TheaterSet=tc.Speed.WarmField=0$TELL"';
    expect(one).toContain(`then ${words}; else`);
    expect(two).toContain(`then ${words}; kept "$n" speed-pipes-vin`);
  });

  it('the colour formats: one the Mac never drew in without the cure, another with it, the first again', () => {
    const cold = line('  speed-coldpipes-vin|speed-coldagain-vin) ');
    const warm = line('  speed-coldwarm-vin) ');
    expect(cold).toContain('pipes "$n" "-TheaterSet=tc.Speed.WarmField=0$TELL,r.SceneColorFormat=1"; coldsaid "$n" 1');
    expect(warm).toContain('pipes "$n" "-TheaterSet=tc.Speed.WarmField=1$TELL,r.SceneColorFormat=0"; coldsaid "$n" 0');
    expect(night).toContain('    [ "$n" != speed-coldagain-vin ] || kept "$n" speed-coldpipes-vin\n');
    // (the engine is asked for the format it draws in, at a frame of the bill)
    expect(line('pipes() {')).toContain(',705:r.PSOPrecache.Resources,706:r.SceneColorFormat")');
  });

  it('the stores of shaders off: for materials by a launch word and a variable, or all of them by one word', () => {
    const at = lines.findIndex((l: string) => l.startsWith('  speed-coldjobs-vin|speed-coldjobswarm-vin|speed-coldall-vin|speed-coldallwarm-vin) '));
    expect(at).toBeGreaterThan(-1);
    const arms = lines.slice(at, at + 4).join('\n');
    expect(arms).toContain('if has "Speed: shader jobs under way" Campaign/TheaterSpeed.cpp; then');
    expect(arms).toContain('speed-coldjobs-vin) once "$NOW$n" coldjobs "$n" 0 -nomaterialshaderddc;;');
    expect(arms).toContain('speed-coldjobswarm-vin) once "$NOW$n" coldjobs "$n" 1 -nomaterialshaderddc;;');
    expect(arms).toContain('speed-coldall-vin) COLDLIMIT=2700 once "$NOW$n" coldjobs "$n" 0 -noshaderddc;;');
    expect(arms).toContain('*) COLDLIMIT=2700 once "$NOW$n" coldjobs "$n" 1 -noshaderddc;; esac');
    expect(arms).toContain('else out "$n" "this game has not the speed log\'s two lines on shader work');
    const fn = body('coldjobs', 'return $c; }');
    // (a plain flight: while a battle waits for its materials the frames run on, and a bill would end before the fight)
    expect(fn).not.toContain('-csv');
    expect(fn).toContain('fly "$D/tool/timed.sh" "$n" "${COLDLIMIT:-1500}" take "-TheaterSteps=$S/vinnitsa.steps.txt" -TheaterFightEveryLook "-TheaterSet=$sets" "$@"');
    expect(fn).not.toMatch(/\brm\b|\bmv\b|\bsudo\b|\bkill\b/);
  });
});

/** The script's own coldjobs(), run in a scratch folder on a log of the test's own; the launch is a stand-in that says its words. */
function flown(log: string, cure: number, word: string): string {
  const dir = mkdtempSync(join(tmpdir(), 'coldjobs-'));
  mkdirSync(join(dir, 'logs'));
  mkdirSync(join(dir, 'out'));
  writeFileSync(join(dir, 'made.log'), log);
  const script = `D='${dir}'; O='${dir}/out'; S=/scenes; TC='${dir}/none'; TELL=",tc.Speed.WarmTell=1"\n`
    + 'levels() { echo "sg.EffectsQuality=2"; }\nclean() { cat; }\n'
    + 'fly() { echo "WORDS $*"; cp "$D/made.log" "$D/logs/$2.log"; }\n'
    + `${body('coldjobs', 'return $c; }')}\ncoldjobs speed-x ${cure} ${word}\n`;
  const run = spawnSync('bash', ['-c', script], { encoding: 'utf8' });
  expect(run.status).toBe(0);
  return run.stdout;
}
const kept = '[2026.12.25-00.02.31:100][ 12]LogTheater: Display: Land battle: the materials ready after 0.2 s (0 shader jobs left)\n';
const compiled = '[2026.12.27-01.02.11:100][ 12]LogTheater: Display: Land battle: waiting for the materials, 412 shader jobs left after 5 s\n'
  + '[2026.12.27-01.02.16:100][312]LogTheater: Display: Land battle: waiting for the materials, 301 shader jobs left after 10 s\n'
  + '[2026.12.27-01.02.40:100][812]LogTheater: Display: Land battle: the materials ready after 33.6 s (0 shader jobs left)\n'
  + '[2026.12.27-01.03.20:100][112]LogTheater: Display: Speed: shader jobs under way, 6 as of this frame: a material first drawn is being fetched\n'
  + '[2026.12.27-01.03.22:100][212]LogTheater: Display: Speed: shader jobs done: at most 6 under way over 0.75 s (10 frames, the longest 230 ms, 3 of them over 33 ms); none for 30 frames since\n';

describe('a cold flight says itself whether it was cold', () => {
  it('launches with the store shader by shader off in the one -TheaterSet word, the cure as asked, the saved picture levels', () => {
    const off = flown(compiled, 0, '-nomaterialshaderddc');
    expect(off).toContain('/tool/timed.sh speed-x 1500 take -TheaterSteps=/scenes/vinnitsa.steps.txt -TheaterFightEveryLook '
      + '-TheaterSet=tc.Speed.WarmField=0,tc.Speed.WarmTell=1,r.ShaderCompiler.JobCacheDDC=0,sg.EffectsQuality=2 -nomaterialshaderddc');
    const on = flown(compiled, 1, '-nomaterialshaderddc');
    expect(on).toContain('-TheaterSet=tc.Speed.WarmField=1,tc.Speed.WarmTell=1,r.ShaderCompiler.JobCacheDDC=0,sg.EffectsQuality=2 -nomaterialshaderddc');
    // (every store off by the one launch word: the variable is not asked beside it)
    const all = flown(compiled, 0, '-noshaderddc');
    expect(all).toContain('-TheaterSet=tc.Speed.WarmField=0,tc.Speed.WarmTell=1,sg.EffectsQuality=2 -noshaderddc');
    expect(all).not.toContain('JobCacheDDC');
  });

  it('cold where the battle waited for its materials, with what the wait and the speed log say', () => {
    const said = flown(compiled, 0, '-nomaterialshaderddc');
    expect(said).toContain('speed-x: A COLD START: the battle waited 33.6 s for its materials (412 shader jobs still to do 5 s in;');
    expect(said).toContain('the speed log has 1 spells of the engine\'s work on shaders');
    expect(said).toContain('      [2026.12.27-01.03.22:100][212]LogTheater: Display: Speed: shader jobs done: at most 6 under way over 0.75 s');
    expect(said).not.toContain('NOT A COLD START');
    // (a wait under five seconds has no waiting line: three seconds of it or more still count as cold)
    const short = flown(kept.replace('after 0.2 s', 'after 4.1 s'), 0, '-nomaterialshaderddc');
    expect(short).toContain('A COLD START: the battle waited 4.1 s for its materials (0 shader jobs still to do 5 s in;');
  });

  it('a plain flight where the words did not take: said in capitals, and nothing of the freeze follows from it', () => {
    const said = flown(kept, 0, '-nomaterialshaderddc');
    expect(said).toContain('speed-x: NOT A COLD START (the battle\'s materials were ready after 0.2 s; 0 spells of shader work in the speed log)');
    expect(said).toContain('This flight is a plain one and says nothing of the freeze');
    expect(said).not.toContain(': A COLD START');
    const none = flown('nothing of the battle\n', 1, '-nomaterialshaderddc');
    expect(none).toContain('NOT A COLD START (the battle\'s materials were ready after no wait at all; 0 spells');
  });
});

/** The script's own coldsaid(), on a log with the engine's word for the colour format or without it. */
function format(log: string, want: number): string {
  const dir = mkdtempSync(join(tmpdir(), 'coldsaid-'));
  mkdirSync(join(dir, 'gpu'));
  writeFileSync(join(dir, 'gpu', 'speed-x.log'), log);
  const run = spawnSync('bash', ['-c', `O='${dir}'\n${body('coldsaid', 'says nothing of a cold start"; fi; }')}\ncoldsaid speed-x ${want}\n`], { encoding: 'utf8' });
  expect(run.status).toBe(0);
  return run.stdout;
}

describe('a flight in a new colour format says whether the format took', () => {
  it('took, by the engine\'s own word', () => {
    expect(format('[2026.12.27-01.00.00:000][706]r.SceneColorFormat = "1"      LastSetBy: Console\n', 1))
      .toContain('speed-x: the scene\'s picture was drawn in colour format 1, which no flight or sitting on this Mac had drawn in');
  });
  it('did not take, or the engine was not heard', () => {
    expect(format('[2026.12.27-01.00.00:000][706]r.SceneColorFormat = "3"      LastSetBy: Scalability\n', 1))
      .toContain('speed-x: THE COLOUR FORMAT WAS NOT SET (asked 1, the engine gives \'3\'): this flight is a plain one');
    expect(format('no word of it\n', 0)).toContain('THE COLOUR FORMAT WAS NOT SET (asked 0, the engine gives \'nothing\')');
  });
});
