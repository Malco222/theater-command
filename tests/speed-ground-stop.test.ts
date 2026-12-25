// The picture standing still on the whole-world map (speed thread, 25 December 2026): while the fine ground of a new part
// of the world is modelled by all four of the engine's workers, the draw thread waits for one of them, 2 to 3 s at a time.
// Two pieces of the night's script ask the Mac about it and about what the whole-game thread's quicker openings give:
// speed-groundstop (one short step run, the ground modelled another way each launch; Tools/speed_night/groundstop.py) and
// speed-openwar (four wars and nine buttons in a sitting; openwar.py). Held here: the readers on logs of the test's own,
// the step files against the game's words, and the pieces' guards and launch words. Nothing here judges a flight.
// @ts-ignore (node's own modules: the test writes small logs and runs the Mac's Python tools on them)
import { spawnSync } from 'node:child_process';
// @ts-ignore
import { existsSync, mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join } from 'node:path';
// @ts-ignore
import { gunzipSync } from 'node:zlib';
import { describe, expect, it } from 'vitest';

const game = 'unreal/TheaterCommand';
const tools = `${game}/Tools/speed_night`;
const night: string = readFileSync(`${tools}/night-speed.sh`, 'utf8');
const speed: string = readFileSync(`${game}/Source/TheaterCommand/Campaign/TheaterSpeed.cpp`, 'utf8');
const player: string = readFileSync(`${game}/Source/TheaterCommand/Campaign/CampaignStepPlayer.cpp`, 'utf8');
const map: string = readFileSync(`${game}/Source/TheaterCommand/Campaign/CampaignMapActor.cpp`, 'utf8');
const python: boolean = spawnSync('sh', ['-c', 'command -v python3']).status === 0;
const byDefault: string = night.split('\n').find((l) => l.startsWith('[ $# -gt 0 ] || set -- ')) ?? '';
/** One piece's lines in the script's list of names, to its closing ";;". */
const piece = (name: string): string => {
  const from = night.indexOf(`\n  ${name}) `);
  expect(from, name).toBeGreaterThan(0);
  return night.slice(from, night.indexOf(';;\n', from));
};
/** A step file's steps, [verb, target, ...], without its notes. */
const stepsOf = (path: string): string[][] => readFileSync(path, 'utf8').split('\n').filter((l: string) => l.trim() && !l.startsWith('#')).map((l: string) => l.split('\t'));
/** A log line at so many seconds past ten. */
const at = (s: number, text: string): string => {
  const ms = Math.round(s * 1000);
  return `[2026.12.26-22.0${Math.floor(ms / 60000)}.${String(Math.floor(ms / 1000) % 60).padStart(2, '0')}:${String(ms % 1000).padStart(3, '0')}][  7]LogTheater: Display: ${text}\n`;
};
const long = (gameMs: number, drawMs: number, jobs = 'Slate 9.5'): string => `Speed: a long frame, 400 ms (game ${gameMs}, draw ${drawMs}, graphics chip 14.3 ms); its jobs in ms (inner jobs counted in their outer ones too): ${jobs}`;
const run = (tool: string, logs: Record<string, string>, told: Record<string, object[]>, words: string[]): string => {
  const folder = mkdtempSync(join(tmpdir(), 'ground-stop-'));
  for (const [name, text] of Object.entries(logs)) writeFileSync(join(folder, `${name}.log`), text);
  for (const [name, steps] of Object.entries(told)) writeFileSync(join(folder, `${name}.steps.jsonl`), steps.map((s) => JSON.stringify(s)).join('\n') + '\n');
  const done = spawnSync('python3', ['-I', `${tools}/${tool}`, folder, ...words], { encoding: 'utf8' });
  expect(done.status, done.stderr).toBe(0);
  return done.stdout;
};

describe('the stops while fine ground is modelled (groundstop.py)', () => {
  const sheet = (key: string, s: number): string => `Speed: fine sheet ${key} was modelled in ${s.toFixed(2)} s on other threads (383 by 620 points)`;
  const built = at(1, 'Campaign data: 2067 regions') + at(3.0, long(5772.3, 47.6)) + at(5.1, long(26.9, 2163.6)) + at(5.11, sheet('0,0', 2.46)) + at(5.12, sheet('0,1', 2.43))
    + at(8, 'Speed: 5.0 s, 10.0 frames a second (worst frame 400.0 ms)') + at(9, 'Steps: 2 steps to play from /x/ground-stop.steps.txt') + at(12.5, long(3484.9, 16.7)) + at(16, long(59.6, 3169.4))
    + at(16.1, sheet('9,0', 3.19)) + at(16.4, 'Steps: 1 (line 7) start CHN 1939-09 seed 1: DID') + at(18, 'Speed: 5.0 s, 50.0 frames a second (worst frame 400.0 ms)')
    + at(22, long(3, 700)) + at(23, `${long(3, 900)}`.replace(' ms);', ' ms) [beside the step player\'s look];')) + at(24, 'Steps: 2 (line 10) look-at Kansas City middle: DID');
  const aside = at(1, 'Speed: tc.Speed.QuietModel set to 3 (-TheaterSet)') + at(9, 'Steps: 2 steps to play from /x') + at(14, sheet('9,0', 8.2)) + at(16, 'Steps: 1 (line 7) start CHN: DID') + at(24, 'Steps: 2 (line 10) look-at Kansas City middle: DID');

  it.skipIf(!python)('counts a stop to the ground only where a sheet was at work through it, and puts it in its step', () => {
    const out = run('groundstop.py', { a: built, b: aside }, { a: [{ n: 1, settled_ms: 3400 }, { n: 2, settled_ms: 2100 }], b: [{ n: 1, settled_ms: 8300 }] }, ['a=as built', 'b=tc.Speed.QuietModel=3']);
    expect(out).toMatch(/as built +5\.3 +2 +3\.2 +3 +2\.7 +50\.0/); // (2,164 and 3,169 ms; the rate is the steps' own, not the launch's)
    expect(out).toMatch(/tc\.Speed\.QuietModel=3 +0\.0 +0 +0\.0 +1 +8\.2/);
    expect(out).toMatch(/as built +2164 +3169 +\.\n/);
    expect(out).toMatch(/as built +3\.4 +2\.1\n/);
    expect(out).toMatch(/tc\.Speed\.QuietModel=3 +8\.3 +-\n/);
    expect(out).toContain('a stop with no ground being modelled, as built: 700 ms, in step 2');
    expect(out).not.toContain('900 ms'); // (the step player's own picture)
    expect(out).toContain('tc.Speed.QuietModel=3: THE STOPS ARE GONE (0.0 s of 5.3)');
    expect(out).not.toContain('ITS LOG SAYS');
  });

  it.skipIf(!python)('says so where the switch was not taken, a flight is missing, or nothing stood as built either', () => {
    const out = run('groundstop.py', { a: aside.replace(/set to 3/, 'set to 0'), b: built }, {}, ['a=as built', 'b=tc.Speed.QuietModel=2', 'c=as built']);
    expect(out).toContain('b: ITS LOG SAYS QuietModel 0, not what it was to fly with');
    expect(out).toContain('c: no log, not flown');
    expect(out).toContain('THE STOPS DID NOT COME AS BUILT EITHER');
  });

  it('reads lines the game writes', () => {
    expect(speed).toContain('TEXT("Speed: %s set to %s (-TheaterSet)")');
    expect(map).toContain('Speed: fine sheet %d,%d was modelled in %.2f s on other threads');
    expect(speed).toMatch(/tc\.Speed\.QuietModel"\), 0,/);
    expect(player).toMatch(/steps to play from/);
  });

  it('flies by its name only, once for every way of modelling the ground, on the whole world', () => {
    expect(byDefault).not.toBe('');
    expect(byDefault).not.toContain('speed-groundstop');
    const mine = piece('speed-groundstop');
    expect(mine).toContain('has "tc.Speed.QuietModel" Campaign/TheaterSpeed.cpp');
    expect(mine).toContain('once "$NOW$n" groundstop "$n"');
    const flown = night.slice(night.indexOf('\ngroundstop() {'), night.indexOf('\n# a land battle in Brian'));
    expect(flown).toContain('ways="0 3 2 1 0"');
    expect(flown).toContain('-TheaterR2RowsAsShipped -TheaterWorld -TheaterFar "${@:2}"');
    expect(flown).toContain('"-TheaterSet=tc.Speed.QuietModel=$way"');
    expect(flown).toContain('-ge "$END"');
    const steps = stepsOf(`${tools}/ground_stop/ground-stop.steps.txt`);
    expect(steps[0]).toEqual(['start', 'CHN 1939-09 seed 1', 'does']);
    expect(steps.slice(1).map((s) => s[0])).toEqual(['look-at', 'look-at', 'look-at', 'look-at']);
  });
});

describe('the ground modelled with helpers of its own (tc.Speed.QuietModel 5)', () => {
  const head: string = readFileSync(`${game}/Source/TheaterCommand/Campaign/TheaterSpeed.h`, 'utf8');
  const textures: string = readFileSync(`${game}/Source/TheaterCommand/Campaign/CampaignTextures.cpp`, 'utf8');

  it('comes switched off, and says how many helpers a sheet has', () => {
    expect(speed).toMatch(/TEXT\("tc\.Speed\.QuietModel"\), 0,/);
    expect(speed).toMatch(/TEXT\("tc\.Speed\.SheetHands"\), 2,/);
    expect(speed).toContain('return QuietModel() == 5 ? FMath::Clamp(CVarSheetHands.GetValueOnGameThread(), 0, 6) : 0;');
    expect(head).toContain('tc.Speed.SheetHands   2 (default)');
  });

  it('keeps every loop of a sheet off the engine\'s workers: none on its way is left without the word', () => {
    // (what a sheet's own thread calls: BuildOver, Build, and the pictures of PrepareFineSheet)
    for (const file of ['CampaignGround.cpp', 'CampaignTerrain.cpp', 'CampaignTextures.cpp']) {
      const text: string = readFileSync(`${game}/Source/TheaterCommand/Campaign/${file}`, 'utf8');
      const loops = text.match(/(?<![\w:"])ParallelFor\(/g)?.length ?? 0;
      const words = text.match(/TheaterSpeed::ModelLoop\(/g)?.length ?? 0;
      expect(loops, file).toBeGreaterThan(0);
      expect(words, file).toBe(loops);
    }
    expect(textures).toContain('TheaterSpeed::ModelLoop(EParallelForFlags::BackgroundPriority | EParallelForFlags::Unbalanced)');
    const snow = map.slice(map.indexOf('int32 ACampaignMapActor::MakeSnowMasksBeyond('), map.indexOf('void ACampaignMapActor::WintersBeyond('));
    expect(snow).toContain('}, TheaterSpeed::ModelLoop());');
    const asked = map.slice(map.indexOf('Sheet->Building = TheaterSpeed::ModelAside(Quiet,'));
    expect(asked.slice(0, asked.indexOf('bFineSheetsComing'))).toContain('}, TheaterSpeed::SheetHands());');
  });

  it('is flown second once the game has it, and its crew is checked with real threads', () => {
    expect(night).toContain('has "tc.Speed.SheetHands" Campaign/TheaterSpeed.cpp && ways="0 5 3 2 0"');
    const tool: string = readFileSync(`${game}/Tools/sheet_crew/run.sh`, 'utf8');
    for (const from of ['\\tstruct FQuietModelling\\n', '\\tthread_local int32 QuietHere', '\\tFQuietModelling::FQuietModelling(']) expect(tool).toContain(from);
    expect(speed).toContain('\tthread_local int32 QuietHere');
    expect(speed).toContain('\tFQuietModelling::FQuietModelling(');
    expect(head).toContain('\tstruct FQuietModelling\n');
  });
});

describe('quicker openings of a war and quicker buttons (openwar.py)', () => {
  const flight = (sculpted: number, setLand: number, still: number): [string, object[]] => [
    at(2, long(7500.1, 47.6, 'StillModelHandOver 109.7')) + at(4, long(26.9, 2163.6)) + at(9, 'Steps: 2 steps to play from /x/open-war.steps.txt')
      + at(13, long(1700 + sculpted + setLand, 16.7, `LayOutWar ${(1500 + sculpted + setLand).toFixed(1)}, SculptedRead ${sculpted.toFixed(1)}, SetLand ${setLand.toFixed(1)}`)) + at(16, long(59.6, 3169.4))
      + at(17, 'Steps: 1 (line 14) load ger-1943-09-late-war.json: DID') + at(19, 'Steps: 2 (line 35) press HOLD THE REAR: DID'),
    [{ n: 1, verb: 'load', target: 'ger-1943-09-late-war.json', verdict: 'DID', fps_low: 0.3, first_ms: null }, { n: 2, verb: 'press', target: 'HOLD THE REAR', verdict: 'DID', fps_low: 1000 / still, first_ms: still + 10 }],
  ];

  it.skipIf(!python)('leaves the launch\'s own frames out of the first war, and gives the stop after it a line of its own', () => {
    const [a, told] = flight(1080, 710, 150);
    const [b, toldB] = flight(260, 230, 25);
    const out = run('openwar.py', { a, b, c: a }, { a: told, b: toldB, c: told }, ['a', 'b', 'c']);
    expect(out).toMatch(/the longest frame +3490 +2190 +3490\n/); // (not the 7,500 ms in which the table itself was built)
    expect(out).toMatch(/its pieces' models +1080 +260 +1080\n/);
    expect(out).toMatch(/rivers and railways +710 +230 +710\n/);
    expect(out).toMatch(/the stop after it +3169 +3169 +3169\n/);
    expect(out).toMatch(/HOLD THE REAR +150 \/ +160 +25 \/ +35 +150 \/ +160\n/);
    expect(out).toContain('ALL steps went the same way');
  });

  it('flies by its name only, only in a game with the five switches, and opens wars that lie beside it', () => {
    expect(byDefault).not.toContain('speed-openwar');
    const mine = piece('speed-openwar');
    expect(mine).toContain('has "tc.Speed.LandQuick" Campaign/CampaignMapActor.cpp');
    expect(mine).toContain('has "tc.Speed.PressAside" Campaign/CampaignPlayerController.cpp');
    const set = /^OPENSET="([^"]+)"/m.exec(night)?.[1].split(',');
    expect(set).toEqual(['tc.Speed.PiecesTogether=1', 'tc.Speed.LandQuick=1', 'tc.Speed.LandOnce=1', 'tc.Speed.HeightsOnce=1', 'tc.Speed.PressAside=2']);
    const steps = stepsOf(`${tools}/open_war/open-war.steps.txt`);
    expect(steps).toHaveLength(29);
    const wars = [...new Set(steps.filter((s) => s[0] === 'load').map((s) => s[1]))];
    expect(wars).toEqual(['ger-1943-09-late-war.json', 'ger-1944-01-late-war.json', 'sui-1944-03-late-war.json']);
    for (const war of wars) {
      const path = [`${tools}/open_war/${war}.gz`, `${tools}/month_wait/${war}.gz`].find((p) => existsSync(p));
      expect(path, war).toBeDefined();
      expect(() => JSON.parse(gunzipSync(readFileSync(path as string)).toString('utf8'))).not.toThrow();
    }
  });
});
