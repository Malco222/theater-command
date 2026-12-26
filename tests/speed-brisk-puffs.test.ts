// tc.Speed.BriskPuffs (the 3D game's battles on land, at sea and in the air): the points of a puff of smoke, fire, dust or
// a tracer worked out all together, a step at a time, and the recipe's rows that every frame asks for read once. On the
// Mac the effects kit's Draw takes 2 to 4 ms of a core a frame in a busy battle, and in the air the game thread does it
// itself. The switch ships OFF until the Mac has timed it. That the picture is the same to the last bit is held by
// Tools/fx_brisk (two kits told the same battle side by side, g++ and clang++); held here: off by default, turned only
// between two Draws, the old way whole behind it, and the reader of its flight (jobturns.py) on a log made up for it.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { spawnSync } from 'node:child_process';
// @ts-ignore
import { tmpdir } from 'node:os';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand';
const read = (file: string): string => readFileSync(`${root}/${file}`, 'utf8');
const speed = read('Source/TheaterCommand/Campaign/TheaterSpeed.cpp');
const kit = read('Source/TheaterCommand/Effects/BattleEffects.cpp');
const core = read('Source/TheaterCommand/Effects/TheaterFxCore.cpp');
const brisk = read('Source/TheaterCommand/Effects/TheaterFxBrisk.inl');
const night = read('Tools/speed_night/night-speed.sh');
const reader = `${root}/Tools/speed_night/jobturns.py`;

describe('a battle\'s puffs worked out all points at once', () => {
  it('is off unless asked for, with no row on the ship list until the Mac has timed it', () => {
    expect(speed).toMatch(/CVarBriskPuffs\(\s*TEXT\("tc\.Speed\.BriskPuffs"\), 0,/);
    expect(read('Source/TheaterCommand/Release2Ship.cpp')).not.toContain('tc.Speed.BriskPuffs');
    expect(read('Source/TheaterCommand/Effects/TheaterFxCore.h')).toMatch(/bool bBrisk = false;/);
  });

  it('is turned on the game thread, between two Draws of the kit and before the next one\'s view is made', () => {
    const at = kit.indexOf('Core.SetBrisk(');
    expect(kit.lastIndexOf('Core.SetBrisk(')).toBe(at);
    const ahead = kit.indexOf('bool FBattleEffects::Ahead(');
    expect(at).toBeGreaterThan(ahead);
    expect(at).toBeLessThan(kit.indexOf('\n}\n', ahead));
    expect(at).toBeLessThan(kit.indexOf('Core.Shake(Now, EyeAt)', ahead));
    for (const from of ['FBattleJolt FBattleEffects::Tick(', 'FBattleJolt FBattleEffects::TickBegin(']) {
      const a = kit.indexOf(from);
      const tick = kit.slice(a, kit.indexOf('\n}\n', a));
      expect(tick).toContain('Ahead(');
      expect(tick.indexOf('Ahead(')).toBeLessThan(tick.indexOf('Core.Draw(Now, Sight)'));
    }
  });

  it('keeps the old way whole: with the switch off every point goes through the loop as before', () => {
    expect(core).toContain('#include "Effects/TheaterFxBrisk.inl"');
    expect(core).toContain('const bool bBriskly = bBrisk && bSrgbBytes &&');
    expect(core).toContain('const int RingLaid = bBriskly ? 0 : bSix ? 6 : Sides;');
    // (a second Setup lays the quick way's rings anew, and the rows of the recipe are read anew when the light's grade turns)
    expect(core).toMatch(/if \(bBrisk\)\s*\{\s*bBrisk = false;[^\n]*\n\s*SetBrisk\(true\);/);
    expect(core).toContain('if (!bBrisk || !RowsKept.bRead || RowsKept.bGrade != bLandGrade)');
    // (told before Setup it must not read rings that are not there yet: a crash the tool met)
    expect(brisk).toContain('!RingCos.empty()');
  });

  it('has its proof beside it, on both compilers, for land, air and sea', () => {
    const run = read('Tools/fx_brisk/run.sh');
    expect(run).toContain('-ffp-contract=off');
    expect(run).toContain('for BATTLE in land air sea');
    expect(run).toContain('g++ clang++');
    expect(read('Tools/fx_brisk/fx_brisk_test.cpp')).toContain('SetBrisk(true)');
  });
});

describe('the pieces that time it on the Mac', () => {
  it('fly by name only, in a game that has the switch, in turns longer than the speed log\'s five seconds', () => {
    const list = night.match(/^\[ \$# -gt 0 \] \|\| set -- (.*)$/m)?.[1] ?? '';
    expect(list).not.toContain('speed-brisk');
    expect(night).toMatch(/^#   speed-brisk-bremen +8 min +BY NAME ONLY/m);
    expect(night).toMatch(/^#   speed-brisk-vin +7 min +BY NAME ONLY/m);
    expect(night).toContain('speed-brisk-bremen|speed-brisk-vin) if ! has "tc.Speed.BriskPuffs" Campaign/TheaterSpeed.cpp; then out');
    expect(night).toContain('jobturns "$n" 470 "$set" -TheaterAirBattle=bremen-b17 -TheaterLookTimeFrom=25'); // (its settings: tests/speed-puffs-cores.test.ts)
    expect(night).toContain('-TheaterLookTimeSettle=2.5 -TheaterLookTimeMeasure=7.5 "-TheaterLookTime=base|$set"');
  });

  it('are read report by report, each beside the base before and after it, and a report astride two windows is left out', () => {
    const folder = mkdtempSync(`${tmpdir()}/jobturns-`);
    try {
      const lines: string[] = [];
      const stamp = (s: number): string => {
        // (begun ten seconds before midnight, so that the clock goes round once on the way)
        const t = (24 * 3600 - 10 + s) % (24 * 3600);
        const two = (n: number): string => String(Math.floor(n)).padStart(2, '0');
        return `[2026.12.27-${two(t / 3600)}.${two((t / 60) % 60)}.${two(t % 60)}:${String(Math.round((t % 1) * 1000)).padStart(3, '0')}][  1]LogTheater: Display: `;
      };
      const events: [number, string][] = [[3, 'Whole look timing: begun, 2 settings (the first, base, the baseline, between every two others), each settled 2.5 s and timed 7.5 s, until the battle ends']];
      const windows = 16;
      for (let w = 0; w < windows; w++) {
        events.push([13 + w * 10, `Whole look timing: window ${w + 1}, ${w % 2 ? 'brisk' : 'base'}: 59.0 frames a second (game 11.00 ms, draw 9.00 ms, graphics chip 14.00 ms), 440 frames timed, 0 longer than 0.1 s left out`]);
      }
      for (let at = 5.4; at < 3 + windows * 10; at += 5.01) {
        // (the kit's cost climbs through the battle; the quick way takes a third off, half in the reports astride a turn)
        const slot = (s: number): number => Math.floor((s - 3) / 10) % 2;
        const cost = 2 + at / 100;
        const share = (slot(at) + slot(Math.max(3, at - 5))) / 2;
        const ms = cost * (1 - share / 3);
        events.push([at, `Speed: 5.0 s, 59.0 frames a second (worst frame 20.0 ms; 0 of 295 over 33 ms, 0 of those beside the step player's look); game ${(9 + ms).toFixed(1)} ms, draw 9.0 ms, graphics chip 14.0 ms`]);
        events.push([at + 0.001, `Speed: ms a frame (jobs inside others are counted in both): AirTick 6.00 (worst 9.0), EffectsKitOnWorker ${ms.toFixed(2)} (worst 4.0), EffectsWait ${(ms - 0.1).toFixed(2)} (worst 4.0), Slate 0.10 (worst 0.2)`]);
      }
      // (the warm chip's own slow spells: seven pictures of the chip's in a row under base at 24 s, six under brisk at 57 s and
      // again at 61 s; four in a row, one long by the game's thread and one of a stop are none)
      const long = (at: number, ms: number, game: number, chip: number): number =>
        events.push([at, `Speed: a long frame, ${ms} ms (game ${game.toFixed(1)}, draw ${ms}.0, graphics chip ${chip.toFixed(1)} ms); its jobs in ms (inner jobs counted in their outer ones too): Slate 0.6`]);
      for (let k = 0; k < 7; k++) long(24 + k * 0.04, 40, 11, 38);
      for (const from of [57, 61.3]) for (let k = 0; k < 6; k++) long(from + k * 0.05, 50, 24, 34.5);
      for (let k = 0; k < 4; k++) long(80 + k * 0.04, 40, 11, 38);
      for (let k = 0; k < 8; k++) long(90 + k * 0.04, 40, 38, 14);
      for (let k = 0; k < 6; k++) long(100 + k * 0.2, 180, 11, 170);
      for (const [at, text] of events.sort((a, b) => a[0] - b[0])) {
        lines.push(stamp(at) + text);
      }
      const log = `${folder}/a.log`;
      writeFileSync(log, `LogInit: Command Line: made up\n${lines.join('\n')}\n`);
      const ran = spawnSync('python3', ['-I', reader, log], { encoding: 'utf8' });
      expect(ran.status, ran.stderr).toBe(0);
      const head = ran.stdout.match(/^16 windows, (\d+) speed reports, (\d+) of them inside one window \((\d+) of base\)$/m);
      expect(head, ran.stdout).not.toBeNull();
      expect(Number(head?.[2])).toBeLessThan(Number(head?.[1]));
      expect(Number(head?.[2])).toBeGreaterThanOrEqual(15);
      const row = (job: string): number[] => (ran.stdout.match(new RegExp(`^ +${job} +(.*)$`, 'm'))?.[1] ?? '').trim().split(/ +/).map(Number);
      const [was, now, saved, middle] = row('EffectsKitOnWorker');
      expect(was).toBeGreaterThan(2.5);
      expect(now / was).toBeCloseTo(2 / 3, 1);
      expect(saved).toBeCloseTo(was - now, 1);
      expect(middle).toBeGreaterThan(0.7);
      expect(row('game')[2]).toBeCloseTo(saved, 0);
      expect(row('draw')[2]).toBe(0);
      expect(ran.stdout).toMatch(/EffectsSend +never ran/);
      expect(ran.stdout).toMatch(/^the chip's own slow spells begun in each setting's turns: base 1 in 80 s, brisk 2 in 80 s$/m);

      // (windows shorter than a report say so plainly, and do not make a number up)
      const short = `${folder}/b.log`;
      writeFileSync(short, `${lines.join('\n').replace(/timed 7\.5 s/, 'timed 1.0 s').replace(/2\.5 s and/, '0.5 s and')}\n`);
      const none = spawnSync('python3', ['-I', reader, short], { encoding: 'utf8' });
      expect(none.status).toBe(1);
      expect(none.stdout).toContain('the windows must be longer than a speed report');
    } finally {
      rmSync(folder, { recursive: true, force: true });
    }
  });
});
