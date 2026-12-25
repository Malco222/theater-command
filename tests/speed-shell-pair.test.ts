// What a look costs that cannot fairly be switched inside one launch (the 3D game's land battles, the Mac's night list).
// The land thread's filmed shell bursts are the case: a burst's smoke stays 15 to 38 seconds, so after the switch goes on
// the older bursts are still drawn piece by piece, and after it goes off the filmed ones are gone at once (its word of
// 25 December 2026). So night-speed.sh flies the same live battle twice under the same placed eyes, the row on from the
// start by its trial word and off by it, and gpupair.py sets the two launches side by side, battle second for battle
// second.
// Held here: the reader finds a table's rows by the game's own lines (a placed eye's start, its stills, its end, and
// the next eye's start where one follows at once); it leaves out the seconds before the older bursts are on the field,
// an eye's first seconds and the frames a still held up; it says what each pass takes without the look and with it,
// what the passes the look leaves alone differ by (the heat between two launches), and whether both launches saw the
// same shells; and the night's list flies each barrage twice, the films first, from a player's distance and from close
// by, with no seed named and nothing taking turns.
// @ts-ignore (node's own modules: the test reads the 3D game's sources from the tree and runs the reader)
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
const battle = readFileSync(`${source}/Battle/LandBattle.cpp`, 'utf8');
const effects = readFileSync(`${source}/Effects/BattleEffects.cpp`, 'utf8');
const ship = readFileSync(`${source}/Release2Ship.cpp`, 'utf8');
const shipHead = readFileSync(`${source}/Release2Ship.h`, 'utf8');
const tool = `${root}/Tools/speed_night/gpupair.py`;
const reader = readFileSync(tool, 'utf8');
const night = readFileSync(`${root}/Tools/speed_night/night-speed.sh`, 'utf8');
const python = spawnSync('python3', ['--version']).status === 0;

/** The reader's pattern of that name, as JavaScript reads it. */
const pattern = (name: string): RegExp => {
  const found = reader.match(new RegExp(`^${name} = re\\.compile\\(r"(.+)"\\)$`, 'm'));
  expect(found, name).not.toBeNull();
  return new RegExp(found![1]);
};
/** A line as the game's printf writes it: each % field filled in turn. */
const written = (format: string, ...values: Array<string | number>): string => {
  let k = 0;
  return format.replace(/%(?:0?\d*d|\.\d+f|s)/g, (field: string) => {
    const value = values[k++];
    if (typeof value === 'string') {
      return value;
    }
    const places = field.match(/\.(\d+)f/);
    const wide = field.match(/%0(\d+)d/);
    return places ? value.toFixed(Number(places[1])) : wide ? String(value).padStart(Number(wide[1]), '0') : String(value);
  });
};
const formatOf = (text: string, start: string): string => {
  const at = text.indexOf(`TEXT("${start}`);
  expect(at, start).toBeGreaterThan(-1);
  return text.slice(at + 6, text.indexOf('")', at));
};

describe('the lines of the game that the pair\'s reader counts by', () => {
  it('reads a placed eye\'s start, its stills and its end', () => {
    const from = written(formatOf(battle, 'Land battle: placed eye %02d from'), 1, 58.04, 32, 1050, 1345, 3, 1050, 1370);
    expect(from).toBe('Land battle: placed eye 01 from 58.0 s for 32 s: at 1050, 1345, 3.0 m up, looking at 1050, 1370');
    expect(from.match(pattern('FROM'))?.slice(1)).toEqual(['01', '58.0', 'at 1050, 1345, 3.0 m up, looking at 1050, 1370']);
    const still = written(formatOf(battle, 'Land battle: placed eye %02d, still'), 0, 2, 50.52);
    expect(still.match(pattern('STILL'))?.slice(1)).toEqual(['00', '50.5']);
    const done = written(formatOf(battle, 'Land battle: placed eye %02d done'), 1, 90.02, 2);
    expect(done.match(pattern('DONE'))?.slice(1)).toEqual(['01', '90.0']);
    // (no end is written for an eye that the next follows at once: the game says "done" only when no eye is held)
    const held = battle.slice(battle.indexOf('if (Now < 0)', battle.indexOf('of two at once, the later in the list')), battle.indexOf('FPlacedEye& E = PlacedEyes[Now];'));
    expect(held).toContain('Land battle: placed eye %02d done at');
    expect(battle.split('Land battle: placed eye %02d done at')).toHaveLength(2);
    expect(reader).toContain('for other in eyes.values():  # (an eye that begins as another ends: the game logs no "done" for that one)');
    // (under a placed eye the battle goes at its own pace, so the seconds between two of these lines are the frames' own)
    expect(battle.slice(battle.indexOf('if (bNew)', battle.indexOf('FPlacedEye& E = PlacedEyes[Now];')))).toMatch(/PlacedPace = 1\.0;\s+SetSpeed\(1\.0\);/);
  });

  it('reads the effects kit\'s own count of shells burst and pieces drawn', () => {
    expect(effects).toContain('static const bool bRoomLog = FParse::Param(FCommandLine::Get(), TEXT("TheaterFxRoomLog"));');
    const room = written(formatOf(effects, 'Battle effects room, the kit\'s clock'), 50, 60, 1080, 59.1, 1080, 3000, 1, 1, 31, 0, 1);
    expect(room).toContain('land hits so far 31, 0 with fewer pieces');
    expect(room.match(pattern('ROOM'))?.slice(1)).toEqual(['60.0', '1080', '31']);
  });
});

/** A made-up launch: the engine's table (its header row last) and a log with the game's own lines. */
type Launch = { film: boolean; heat: number; shells: number; until: number };
const fps = 20;
const opens = 300;
const names = ['EVENTS', 'FrameTime', 'GPUTime', 'GameThreadTime', 'RenderThreadTime', 'RHIThreadTime', 'GPU/Basepass', 'GPU/ShadowDepths', 'GPU/Translucency', 'GPU/Unaccounted', 'Theater/GameThread/EffectsAsked'];
const rowAt = (second: number): number => opens + Math.round((second - 2) * fps);
const tag = (frame: number, text: string): string => `[2026.12.27-04.${String(10 + Math.floor(frame / 1200)).padStart(2, '0')}.${String(Math.floor(frame / 20) % 60).padStart(2, '0')}:000][${String(frame % 1000).padStart(3, ' ')}]LogTheater: ${text}`;
const lay = (folder: string, name: string, launch: Launch): string[] => {
  const marks: Array<[number, string]> = [
    [2, 'Display: Land battle: placed eye 00 from 2.0 s for 56 s: at 1050, 1315, 10.0 m up, looking at 1050, 1370'],
    [2.5, 'Display: Land battle: placed eye 00, still 00 at 2.5 s'],
    [26.5, 'Display: Land battle: placed eye 00, still 01 at 26.5 s'],
    [50.5, 'Display: Land battle: placed eye 00, still 02 at 50.5 s'],
    [58, 'Display: Land battle: placed eye 01 from 58.0 s for 32 s: at 1050, 1345, 3.0 m up, looking at 1050, 1370'],
    [58.5, 'Display: Land battle: placed eye 01, still 00 at 58.5 s'],
    [82.5, 'Display: Land battle: placed eye 01, still 01 at 82.5 s'],
    [90, 'Display: Land battle: placed eye 01 done at 90.0 s: 2 stills'],
  ];
  const burst = (second: number): number => Math.floor(launch.shells * Math.min(1, Math.max(0, second - 4) / 71));
  for (let second = 10; second <= 90; second += 10) {
    const pieces = Math.floor((launch.film ? 0.45 : 1) * 60 * burst(second));
    marks.push([second, `Battle effects room, the kit's clock ${(second - 10).toFixed(1)} to ${second.toFixed(1)} s: the most drawn ${pieces} at ${(second - 1).toFixed(1)} s, asked ${pieces} then, of room 3000; 1 of 1 sections in use now; land hits so far ${burst(second)}, 0 with fewer pieces (burst.far), keeping 1.00 of their pieces on average`]);
  }
  // (a real log has a tagged line every 300 frames at most: the reader counts the thousands by them)
  for (let second = 2; second < 92; second += 9) {
    marks.push([second + 0.2, 'Display: Land battle: speed census (a made-up line)']);
  }
  const log = marks.filter((mark) => mark[0] <= launch.until).sort((a, b) => a[0] - b[0]).map((mark) => tag(rowAt(mark[0]), mark[1]));
  const stills = new Set([2.5, 26.5, 50.5, 58.5, 82.5].map(rowAt));
  const rows: string[] = [];
  for (let frame = 0; frame < rowAt(launch.until + 1.5); ++frame) {
    const second = 2 + (frame - opens) / fps;
    const smoke = Math.min(2, Math.max(0, second - 5) * 2 / 35); // (the older bursts' smoke on the field)
    // (the films: cheaper from a player's distance, dearer where one piece fills the picture)
    const share = !launch.film ? 1 : second >= 58 ? 1.5 : 0.6;
    const wobble = ((frame * 7919) % 13 - 6) / 200;
    const translucency = launch.heat * (1 + smoke * share) + wobble;
    const asked = launch.heat * (0.3 + smoke * (launch.film ? 0.35 : 0.6));
    const base = launch.heat * 6;
    const shade = launch.heat * 4;
    rows.push(['', stills.has(frame) ? 180 : 1000 / fps, (base + shade + translucency + 5).toFixed(3), 9.1, 14, 2, base.toFixed(3), shade.toFixed(3), translucency.toFixed(3), 5, asked.toFixed(3)].join(','));
  }
  const csv = join(folder, `${name}.csv`);
  const text = join(folder, `${name}.log`);
  writeFileSync(csv, [names.join(','), ...rows, names.join(','), '[HasHeaderRowAtEnd],1'].join('\n') + '\n');
  writeFileSync(text, log.join('\n') + '\n');
  return [csv, text];
};
const read = (without: Launch, withIt: Launch, ...words: string[]): string => {
  const folder = mkdtempSync(join(tmpdir(), 'pair-'));
  const out = spawnSync('python3', ['-I', tool, ...lay(folder, 'spikes', without), ...lay(folder, 'shells', withIt), 'GPU/', 'Theater/', ...words], { encoding: 'utf8' });
  expect(out.status, out.stderr).toBe(0);
  return out.stdout as string;
};
const lineOf = (text: string, start: string, nth = 0): string => text.split('\n').filter((line) => line.trimStart().startsWith(start))[nth] ?? '';
const saved = (line: string): number => Number(line.match(/saved +([+-][\d.]+)/)![1]);

describe('two launches of one barrage set side by side (gpupair.py)', () => {
  const spikes: Launch = { film: false, heat: 1, shells: 40, until: 90 };
  const shells: Launch = { film: true, heat: 1.03, shells: 40, until: 90 };

  it.runIf(python)('says what each pass takes without the films and with them, eye by eye, from battle second 30', () => {
    const out = read(spikes, shells, 'from=30');
    expect(out).toContain('read from battle second 30, an eye\'s first 3 s left out');
    // (the eye that the next follows at once is ended by that one's start: 30 to 58 s is six spans, the last a short one)
    const far = lineOf(out, '== placed eye 00');
    expect(far).toContain('from battle 2 s, at 1050, 1315, 10.0 m up, looking at 1050, 1370');
    expect(far).toContain('6 spans of 5 s in both');
    expect(far).not.toContain('read as far as both go');
    // (28 s of 20 frames a second: the frames before second 30 and the long frame of the still at 50.5 s are left out; a
    // row or two more or less, since the seconds between two of the game's lines are shared out by the frames' own time)
    const rows = far.match(/: (\d+) rows without, (\d+) with/)!.slice(1).map(Number);
    expect(rows[0]).toBe(rows[1]);
    expect(Math.abs(rows[0] - (28 * fps - 1))).toBeLessThanOrEqual(3);
    const near = lineOf(out, '== placed eye 01');
    expect(near).toContain('from battle 58 s, at 1050, 1345, 3.0 m up');
    expect(near).toContain('6 spans of 5 s in both');
    // (from a player's distance the films save, close by they cost: each eye has its own answer)
    expect(saved(lineOf(out, 'GPU/Translucency  ', 0))).toBeGreaterThan(0.5);
    expect(saved(lineOf(out, 'GPU/Translucency  ', 1))).toBeLessThan(-0.9);
    expect(saved(lineOf(out, 'Theater/GameThread/EffectsAsked', 0))).toBeGreaterThan(0.3);
    // (the passes the look leaves alone are 3 in 100 dearer in the second launch: its heat, said beside the reading)
    expect(lineOf(out, 'ALL PASSES but GPU/Translucency (heat, where the look leaves them alone)', 0)).toMatch(/10\.00 -> +10\.30 +\(\+3\.0%\)/);
    expect(lineOf(out, 'GPU/Translucency by span, without/with:', 0)).toMatch(/30 s [\d.]+\/[\d.]+ +35 s .* 55 s /);
    expect(lineOf(out, 'GPU/Translucency by span, without/with:', 1)).toMatch(/60 s [\d.]+\/[\d.]+ .* 85 s /);
    // (both launches saw the same shells, and the kit drew under half the pieces with the films)
    expect(out).toContain('without: the most pieces the kit drew at once 2400; shells and bombs burst in the ground by the kit\'s 30 s 14, by the kit\'s 60 s 31, by the kit\'s 90 s 40');
    expect(out).toContain('with: the most pieces the kit drew at once 1080;');
    expect(out).not.toContain('DID NOT SEE THE SAME SHELLS');
  });

  it.runIf(python)('reads from the eye\'s start where no second is named, less its first three', () => {
    const out = read(spikes, shells);
    expect(out).toContain('read from battle second 0, an eye\'s first 3 s left out');
    expect(lineOf(out, '== placed eye 00')).toContain('11 spans of 5 s in both');
    expect(lineOf(out, 'GPU/Translucency by span, without/with:', 0)).toMatch(/: +5 s [\d.]+\/[\d.]+ +10 s /);
  });

  it.runIf(python)('says so where the launches saw different shells, and reads a launch that stopped early as far as it went', () => {
    const few = read(spikes, { ...shells, shells: 6 }, 'from=30');
    expect(few).toContain('THE TWO LAUNCHES DID NOT SEE THE SAME SHELLS (40 against 6 by the kit\'s 90 s): the spans below are not like for like');
    const short = read(spikes, { ...shells, until: 70 }, 'from=30');
    expect(lineOf(short, '== placed eye 00')).toContain('6 spans of 5 s in both');
    const near = lineOf(short, '== placed eye 01');
    // (61 to 71.5 s: two spans and a short third)
    expect(near).toContain('3 spans of 5 s in both');
    expect(near).toContain('read as far as both go');
    expect(short).not.toContain('DID NOT SEE THE SAME SHELLS');
    // (a log without a placed eye: said, and nothing set side by side)
    const folder = mkdtempSync(join(tmpdir(), 'pair-'));
    const [csv, log] = lay(folder, 'spikes', spikes);
    const bare = join(folder, 'bare.log');
    writeFileSync(bare, tag(5, 'Display: nothing of an eye') + '\n');
    const none = spawnSync('python3', ['-I', tool, csv, bare, csv, log], { encoding: 'utf8' });
    expect(none.status, none.stderr).toBe(0);
    expect(none.stdout).toContain('(no placed eye in one of the logs: nothing to set side by side)');
    expect(none.stdout).toContain('without: no \'Battle effects room\' lines');
  });
});

describe('the night\'s list flies each barrage twice (speed-shells-*, speed-spikes-*)', () => {
  const order = night.match(/^\[ \$# -gt 0 \] \|\| set -- (.+)$/m)![1].split(' ');
  const pair = night.slice(night.indexOf('shellpair() {'), night.indexOf('TICKET="$T/land_fix/scenes/vinnitsa.json"'));

  it('the films first, then the same battle as before, pair by pair', () => {
    const at = order.indexOf('speed-shells-nor');
    expect(order.slice(at - 1, at + 5)).toEqual(['speed-warmlean-vin', 'speed-shells-nor', 'speed-spikes-nor', 'speed-shells-pro', 'speed-spikes-pro', 'speed-leaves-vin']);
    expect(night).toMatch(/^#   speed-shells-nor, speed-spikes-nor, speed-shells-pro, speed-spikes-pro +3\.5 min each +WHAT A BARRAGE COSTS AS MOVING PICTURES/m);
    expect(night).toContain('speed-shells-nor) once "$NOW$n" shellpair "$n" normandy-1944 "$SHELLSNOR" -TheaterR2With=shellfilm speed-spikes-nor;;');
    expect(night).toContain('speed-spikes-nor) once "$NOW$n" shellpair "$n" normandy-1944 "$SHELLSNOR" -TheaterR2Without=shellfilm speed-shells-nor;;');
    expect(night).toContain('speed-shells-pro) once "$NOW$n" shellpair "$n" prokhorovka-1943 "$SHELLSPRO" -TheaterR2With=shellfilm speed-spikes-pro;;');
    expect(night).toContain('*) once "$NOW$n" shellpair "$n" prokhorovka-1943 "$SHELLSPRO" -TheaterR2Without=shellfilm speed-shells-pro;; esac; fi;;');
    // (only in a game that has the row; one without leaves all four out, unmarked)
    expect(night).toContain('speed-shells-nor|speed-spikes-nor|speed-shells-pro|speed-spikes-pro) if ! has \'"shellfilm"\' Release2Ship.cpp; then out "$n" "this game has no row shellfilm yet');
    // (the trial words are the ship list's own, and they set a row's variable either way)
    expect(shipHead).toContain('-TheaterR2Without=Key,Key leaves the named ones off, and -TheaterR2With=Key,Key turns on the named');
    expect(ship).toContain('Variable->Set(bOn ? 1 : 0, ECVF_SetByCode);');
  });

  it('with no seed named and nothing taking turns, so that both launches see the same shells from the start', () => {
    expect(pair).toContain('price "$n" "-TheaterLandLive=$live" "-TheaterLandScript={OUT}" "-TheaterLandEyes=$eye" -TheaterLandEyesEvery=24 -TheaterFxRoomLog "$word"; c=$?');
    expect(pair).not.toContain('TheaterLandSeed');
    expect(pair).not.toContain('TheaterLookTime');
    expect(pair).not.toContain('tc.Battle.ShellFilm=');
    // (whichever of a pair flies second reads both, the launch without the row named first to the reader)
    expect(pair).toContain('if [ "$word" = -TheaterR2With=shellfilm ]; then with="$n"; without="$other"');
    expect(pair).toContain('python3 -I "$b" "$O/gpu/$without.csv" "$O/gpu/$without.log" "$O/gpu/$with.csv" "$O/gpu/$with.log" GPU/ Theater/ from=30');
    expect(pair).toContain('the pair is read once $other has flown too');
    // (and each launch says so where its bursts were not what its word asked for)
    expect(pair).toContain('THE FILMED BURSTS WERE NOT DRAWN');
    expect(pair).toContain('THE FILMED BURSTS WERE DRAWN in the launch that should have none');
  });

  it('from a player\'s distance and then from close by, on the ground the battle shells first', () => {
    const eyes = (name: string): number[][] => night.match(new RegExp(`${name}="([^"]+)"`))![1].split(',').map((eye: string) => eye.split('/').map(Number));
    for (const [name, x, y] of [['SHELLSNOR', 1050, 1370], ['SHELLSPRO', 1690, 1385]] as Array<[string, number, number]>) {
      const [far, near] = eyes(name);
      // (battle second, seconds, x, y, height, look x, look y, the look point's height, lens)
      expect(far).toEqual([2, 56, x, y - 55, 10, x, y, 1, 55]);
      expect(near).toEqual([58, 32, x, y - 25, 3, x, y, 1, 55]);
      // (the second follows the first at once, and both end inside what the table holds: 8,500 frames at 60 a second are 141 s)
      expect(far[0] + far[1]).toBe(near[0]);
    }
    expect(pair).toContain('-csvCaptureFrames=8500');
  });
});
