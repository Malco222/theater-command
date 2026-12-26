// tc.Speed.PuffsCores (the 3D game's land and air battles, 26 December 2026): the effects kit's smoke, flak, fire and
// tracers laid over several cores, a stretch of the puffs to each, and turned into the graphics chip's form the same way.
// Over the target of the Mac's Bremen raids of 24 December the kit took 5 to 11.7 ms a frame with the game thread waiting
// for all of it, and the picture fell from 60 to between 41 and 54 a second. The switch ships OFF until the Mac has timed
// it. That the picture is the same to the last bit, and that no two threads touch one place, is held by Tools/fx_cores
// (two kits told the same battle side by side; g++, clang++ and the thread check); held here: off by default, turned only
// between two Draws, never at sea, and the flight that prices it with its reader, on a log made up in the game's words.
// @ts-ignore (node's own modules: the test reads the game's sources and runs the Mac's shell and Python tools)
import { spawnSync } from 'node:child_process';
// @ts-ignore
import { mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand';
const tools = `${root}/Tools/speed_night`;
const source = (file: string): string => readFileSync(`${root}/Source/TheaterCommand/${file}`, 'utf8');
const night: string = readFileSync(`${tools}/night-speed.sh`, 'utf8');
const speed = source('Campaign/TheaterSpeed.cpp');
const kit = source('Effects/BattleEffects.cpp');
const core = source('Effects/TheaterFxCore.cpp');
const head = source('Effects/TheaterFxCore.h');

/** A function of a source file, from its first words to its closing brace (the kit's stand one step in). */
const whole = (text: string, first: string, end = '\n}\n'): string => {
  const at = text.indexOf(first);
  expect(at, first).toBeGreaterThan(-1);
  return text.slice(at, text.indexOf(end, at) + end.length);
};

describe("a battle's puffs laid over several cores", () => {
  it('is off unless asked for, with no row on the ship list until the Mac has timed it', () => {
    expect(speed).toMatch(/CVarPuffsCores\(\s*TEXT\("tc\.Speed\.PuffsCores"\), 0,/);
    expect(source('Release2Ship.cpp')).not.toContain('tc.Speed.PuffsCores');
    expect(source('Effects/BattleEffects.h')).toContain('bool bGroundShared = false;');
  });

  it('is turned on the game thread, between two Draws of the kit', () => {
    const ahead = whole(kit, 'bool FBattleEffects::Ahead(');
    expect(ahead).toContain('bGroundShared && TheaterSpeed::PuffsCores()');
    expect(ahead).toContain('Core.SetRun(');
    expect(ahead.indexOf('Core.SetRun(')).toBeLessThan(ahead.indexOf('Core.Shake(Now, EyeAt)'));
    expect(kit.split('Core.SetRun(')).toHaveLength(2);
  });

  it('is for scenes whose ground only reads: the land and the air say so, the sea does not', () => {
    // (the sea's deck under a point is worked out from the ship's hull the first time it is asked for)
    expect(source('Battle/SeaBattle.cpp')).not.toContain('SetGroundShared');
    expect(source('Battle/LandBattle.cpp').split('SetGroundShared(true)')).toHaveLength(2);
    expect(source('Battle/AirBattle.cpp').split('SetGroundShared(true)')).toHaveLength(3); // (the air's kit and the ground's own)
    expect(source('Battle/AirStage.cpp').split('SetGroundShared(true)')).toHaveLength(2);
    // (what they give the kit is a const read)
    expect(source('Battle/AirStage.h')).toMatch(/double GroundZ\(const FVector& \w+\) const;/);
    expect(source('Battle/LandField.h')).toMatch(/double HeightAt\(double X, double Y, Drawn\* OutWhat = nullptr\) const;/);
  });

  it('lays on another thread with functions that may not change the kit, and takes back what a refused stretch wrote', () => {
    for (const name of ['Lay', 'LayBit', 'LayOwn', 'LaySmokeFilm', 'LayBlast']) {
      expect(head, name).toMatch(new RegExp(`(int|void) ${name}\\(Pen& Quill, [^;]*\\) const;`));
    }
    expect(whole(core, 'void Battle::LayStretch(', '\n\t}\n')).toMatch(/^void Battle::LayStretch\(Sheet& S, double Now, const View& Eye\) const\n/);
    // (all a laid piece writes on itself: anything new here must be taken back in LayOver too)
    const piece = head.slice(head.indexOf('struct Bit\n'), head.indexOf('using RunFn = '));
    expect(piece.match(/\bmutable \w+ \w+/g)).toEqual(['mutable bool bShown', 'mutable float FloorZ']);
    const over = whole(core, 'size_t Battle::LayOver(', '\n\t}\n');
    expect(over).toContain('Was.B->bShown = Was.bShown;');
    expect(over).toContain('Was.B->FloorZ = Was.FloorZ;');
  });

  it('has its proof beside it: both compilers and the thread check, on land, in the air, at sea and in a thick raid', () => {
    const run = readFileSync(`${root}/Tools/fx_cores/run.sh`, 'utf8');
    expect(run).toContain('-ffp-contract=off');
    expect(run).toContain('g++ clang++ threads');
    expect(run).toContain('-fsanitize=thread');
    expect(run).toContain('for BATTLE in land air sea raid');
    const test = readFileSync(`${root}/Tools/fx_cores/fx_cores_test.cpp`, 'utf8');
    for (const way of ['from the last stretch to the first', 'a room that is full', "from the general's height", 'the smoke thinned', 'on and off']) {
      expect(test).toContain(way);
    }
  });
});

const names = ['brisk', 'cores', 'all'];

/** The Bremen raid as the Mac's log had it: 2 ms of the kit on the way in, 9 over the target, 1.3 on the way home. */
function flown(): string {
  const events: [number, string][] = [[36, 'Whole look timing: begun, 4 settings (the first, base, the baseline, between every two others), each settled 2.5 s and timed 7.5 s, until the battle ends']];
  const setting = (s: number): string => {
    const slot = Math.max(0, Math.floor((s - 36) / 10));
    return slot % 2 === 0 ? 'base' : names[Math.floor(slot / 2) % names.length]!;
  };
  for (let w = 1; 36 + w * 10 < 440; w++) {
    events.push([36 + w * 10, `Whole look timing: window ${w}, ${setting(36 + w * 10 - 1)}: 50.0 frames a second (game 12.00 ms, draw 9.00 ms, graphics chip 14.00 ms), 400 frames timed, 0 longer than 0.1 s left out`]);
  }
  for (let at = 5.2; at < 440; at += 5.01) {
    const share = (what: (name: string) => number): number => (what(setting(at)) + what(setting(Math.max(0, at - 4.9)))) / 2;
    const thick = at > 80 && at < 285;
    const ms = (thick ? 9 : at <= 80 ? 2 : 1.3) * share((s) => (s === 'base' ? 1 : s === 'brisk' ? 0.62 : 0.32));
    const send = (thick ? 2.5 : 0.5) * share((s) => (s === 'all' ? 0.3 : 1));
    const game = 4 + ms + send;
    const fps = thick ? 60 - game : 60;
    events.push([at, `Speed: 5.0 s, ${fps.toFixed(1)} frames a second (worst frame 30.0 ms; 0 of 275 over 33 ms, 0 of those beside the step player's look); game ${game.toFixed(1)} ms, draw 9.0 ms, graphics chip 14.0 ms`]);
    events.push([at + 0.001, `Speed: ms a frame (jobs inside others are counted in both): AirTick ${(game - 1).toFixed(2)} (worst 20.0), EffectsKitOnWorker ${ms.toFixed(2)} (worst 15.0), EffectsWait ${ms.toFixed(2)} (worst 15.0), EffectsSend ${send.toFixed(2)} (worst 4.0)`]);
  }
  const stamp = (s: number): string => `[${new Date(Date.UTC(2026, 11, 29, 3, 0, 0) + Math.round(s * 1000)).toISOString().replace(/-/g, '.').replace('T', '-').replace(/:/g, '.').replace(/\.(\d{3})Z$/, ':$1')}][  1]LogTheater: Display: `;
  return `LogInit: Command Line: made up\n${events.sort((a, b) => a[0] - b[0]).map(([at, text]) => stamp(at) + text).join('\n')}\n`;
}

/** The night's own line for the piece, in a game with these switches, the launch played by a stand-in. */
function rehearsed(piece: string, switches: string): { said: string; words: string[] } {
  const folder = mkdtempSync(join(tmpdir(), 'puffscores-'));
  try {
    const game = join(folder, 'game');
    for (const made of ['Source/TheaterCommand/Campaign', 'Source/TheaterCommand/Look', 'Content/Data/AirBattles']) mkdirSync(join(game, made), { recursive: true });
    writeFileSync(join(game, 'Source/TheaterCommand/Campaign/TheaterSpeed.cpp'), switches);
    writeFileSync(join(game, 'Source/TheaterCommand/Look/WholeLook.cpp'), 'TEXT("TheaterLookTimeFrom=")');
    writeFileSync(join(game, 'Content/Data/AirBattles/bremen-b17.json'), '{}');
    mkdirSync(join(folder, 'tool'));
    mkdirSync(join(folder, 'logs'));
    writeFileSync(join(folder, 'tool/jobturns.py'), readFileSync(`${tools}/jobturns.py`));
    writeFileSync(join(folder, 'tool/stutters.py'), readFileSync(`${tools}/stutters.py`));
    writeFileSync(join(folder, 'made-up.log'), flown());
    writeFileSync(join(folder, 'words'), '');
    const at = night.indexOf('\njobturns() {') + 1, stalls = night.indexOf('\nstutters() {') + 1, line = night.indexOf('\n  speed-brisk-bremen|speed-brisk-vin) if') + 1;
    const has = night.indexOf('\nhas() {') + 1;
    writeFileSync(join(folder, 'fn.sh'), `D="${folder}"; O="${folder}/speed"; P="${game}"; TC="${folder}"; S="${folder}/steps"; NOW=""; mkdir -p "$O"
${night.slice(has, night.indexOf('\n', has))}
clean() { sed -E 's/^\\[[^]]*\\]\\[ *[0-9]+\\]LogTheater: (Display: )?//'; }
fly() { printf '%s\\n' "$@" > "$D/words"; cp "$D/made-up.log" "$D/logs/$2.log"; }
out() { echo "LEFT OUT $*"; }
once() { shift; "$@"; }
${night.slice(at, night.indexOf('return $c; }\n', at) + 'return $c; }\n'.length)}
${night.slice(stalls, night.indexOf('; }\n', stalls) + '; }\n'.length)}
n=${piece}
case "$n" in
${night.slice(line, night.indexOf('fi;;\n', line) + 'fi;;\n'.length)}esac
`);
    const ran = spawnSync('bash', [join(folder, 'fn.sh')], { encoding: 'utf8' });
    expect(ran.stderr.replace(/.*heat\/heat.*\n/g, '')).toBe('');
    return { said: ran.stdout, words: readFileSync(join(folder, 'words'), 'utf8').trim().split('\n') };
  } finally {
    rmSync(folder, { recursive: true, force: true });
  }
}

describe('the raid that prices it on the Mac (speed-brisk-bremen)', () => {
  const both = 'TEXT("tc.Speed.BriskPuffs") TEXT("tc.Speed.PuffsCores")';

  it("flies three ways in turns with today's between every two, in a game that has the switch", () => {
    const { words } = rehearsed('speed-brisk-bremen', both);
    expect(words).toContain('-TheaterAirBattle=bremen-b17');
    const sets = words.find((w) => w.startsWith('-TheaterLookTime='))!.slice('-TheaterLookTime='.length).split('|');
    expect(sets).toEqual(['base', 'brisk:tc.Speed.BriskPuffs=1', 'cores:tc.Speed.BriskPuffs=1,tc.Speed.PuffsCores=1', 'all:tc.Speed.BriskPuffs=1,tc.Speed.PuffsCores=1,tc.Speed.LeanPuffs=1,tc.Speed.HoldAway=1']);
    for (const name of sets.join(',').match(/tc\.Speed\.\w+/g)!) {
      expect(speed, name).toMatch(new RegExp(`TEXT\\("${name.replace(/\./g, '\\.')}"\\), 0,`));
    }
    // (an older game: the first switch alone; one without either: left out)
    expect(rehearsed('speed-brisk-bremen', 'TEXT("tc.Speed.BriskPuffs")').words).toContain('-TheaterLookTime=base|brisk:tc.Speed.BriskPuffs=1');
    expect(rehearsed('speed-brisk-bremen', '').said).toContain('LEFT OUT speed-brisk-bremen');
  });

  it('tells the minutes over the target on their own, with the pictures a second', () => {
    const { said } = rehearsed('speed-brisk-bremen', both);
    const [flight, thick] = said.split('the thick of it: ');
    expect(thick, said).toBeDefined();
    const row = (text: string, name: string, job: string): number[] => {
      const block = text.slice(text.search(new RegExp(`^ *${name}: `, 'm')));
      return new RegExp(`\\n +${job} +(.*)`).exec(block)![1]!.trim().split(/ +/).map(Number);
    };
    for (const [name, left] of [['brisk', 0.62], ['cores', 0.32], ['all', 0.32]] as const) {
      const [was, now] = row(thick!, name, 'EffectsKitOnWorker') as [number, number];
      expect(was, name).toBeGreaterThan(7.5);
      expect(now / was, name).toBeCloseTo(left, 1);
      expect(row(flight!, name, 'EffectsKitOnWorker')[0], name).toBeLessThan(was - 1.5);
      const reports = new RegExp(`^ *${name}: (\\d+) reports, ([\\d.]+) pictures a second beside base's ([\\d.]+)$`, 'm').exec(thick!)!;
      expect(Number(reports[1]), name).toBeGreaterThanOrEqual(3);
      expect(Number(reports[2]), name).toBeGreaterThan(Number(reports[3]) + 2);
    }
    expect(row(thick!, 'all', 'EffectsSend')[3]).toBeCloseTo(1.75, 1); // (the middle: a report astride the target's edge is no part of it)
    expect(row(thick!, 'all', 'game')[3]).toBeGreaterThan(row(thick!, 'cores', 'game')[3]! + 1);
  });

  it('says what the long pictures are made of, and what the hidden map and the scene\'s own parts take', () => {
    const { said } = rehearsed('speed-brisk-bremen', both);
    expect(said).toContain('speed-brisk-bremen: what held the game thread in its long pictures:');
    expect(said).toMatch(/1 logs, \d+ long pictures by the game thread \(26 ms or more\)/);
    for (const job of ['AirTick', 'AirDraw', 'MapUpdate']) {
      expect(said, job).toMatch(new RegExp(`\\n +${job} +`));
    }
  });

  it('leaves the piece on the ground as it was: one switch, no thick part', () => {
    const { said, words } = rehearsed('speed-brisk-vin', both);
    expect(words).toContain('-TheaterLookTime=base|brisk:tc.Speed.BriskPuffs=1');
    expect(said).not.toContain('the thick of it');
  });
});
