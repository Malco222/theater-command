// What the woods' shadows from the general's height cost on the Mac (the thread "Continue cutting waste from the
// graphics", 26 December 2026: the row "woodshade", OFF until Brian has seen it and the Mac has priced it). night-speed.sh's
// pieces speed-woodshade-snow and speed-woodshade-nor hold one launch under an eye that stands 200 m up over the thickest
// woods, then ride it sideways and back, down and up again, and take the shadows away in turns; woodshade.py reads the log.
// Held here: the pieces fly by name only and only in a game that has the row and its switch; the eyes follow one another
// with room between them, stay inside the field and under the height a placed eye is held to, and end where the next
// begins; the reader tells a price put into made-up launches, standing and moving apart, holds it against the bar, says
// which stills show the shadows, and gives no reading where the row was not laid, nothing turned or one half is missing.
// @ts-ignore (node's own modules: the test reads the night's script from the tree and runs it and the reader)
import { spawnSync } from 'node:child_process';
// @ts-ignore
import { chmodSync, mkdirSync, mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand';
const tools = `${root}/Tools/speed_night`;
const source = `${root}/Source/TheaterCommand`;
const night: string = readFileSync(`${tools}/night-speed.sh`, 'utf8');
const reader: string = readFileSync(`${tools}/woodshade.py`, 'utf8');
const fn = night.slice(night.indexOf('\nwoodshade() {'), night.indexOf('return $c; }', night.indexOf('\nwoodshade() {')) + 12);
const piece = night.slice(night.indexOf('  speed-woodshade-snow|speed-woodshade-nor) if'), night.indexOf('  speed-fartrees-snow|'));
const eyesOf = (name: string): number[][] => night.match(new RegExp(`^${name}="([^"]+)"`, 'm'))![1].split(',').map((e) => e.split('/').map(Number));

/** How a made-up game behaves: what the shadows cost each thread a frame while the eye stands or moves, and what may be wrong with it. */
type Game = { chip: (moves: boolean) => number; draw?: number; laid?: boolean; turns?: boolean; eyes?: number[][] };

/** One launch in the game's own words: windows of 3 and 4 s in turns from its first second, the eyes at their battle seconds, two real ones each. */
function played(game: Game): string {
  const eyes = game.eyes ?? eyesOf('WOODSVIN');
  const lines: [number, string][] = [[-20, '-TheaterR2With=woodshade "-TheaterLookTime=base|bare:tc.Battle.WoodShade=0" -TheaterLookTimeSettle=3 -TheaterLookTimeMeasure=4']];
  if (game.laid !== false) lines.push([-10, 'Land battle: 53975 trees of 5 kinds throw their shadow from where they are drawn with none, to 800 m, by stand-ins never seen of 4.0 triangles each (woodshade)']);
  eyes.forEach((e, k) => {
    lines.push([2 * e[0], `Land battle: placed eye 0${k} from ${e[0]}.0 s for ${e[1]} s: at ${e[2]}, ${e[3]}, ${e[4]}.0 m up, looking at ${e[5]}, ${e[6]}`]);
    if (e.length > 9) lines.push([2 * e[0] + 0.001, `Land battle: placed eye 0${k} rides to ${e[9]}, ${e[10]}, ${e[11]}.0 m up`]);
    for (let s = 0; 24 * s + 0.5 < 2 * e[1]; s++) lines.push([2 * e[0] + 0.5 + 24 * s, `Land battle: placed eye 0${k}, still 0${s} at ${e[0] + 12 * s}.2 s`]);
    lines.push([2 * (e[0] + e[1]), `Land battle: placed eye 0${k} done at ${e[0] + e[1]}.0 s: 4 stills`]);
  });
  const last = eyes[eyes.length - 1], end = 2 * (last[0] + last[1]);
  for (let n = 0; 7 * (n + 1) < end + 20; n++) {
    const bare = n % 2 === 1, middle = 7 * n + 5, moves = eyes.some((e) => e.length > 9 && middle >= 2 * e[0] && middle <= 2 * (e[0] + e[1]));
    if (n > 0 && game.turns !== false) lines.push([7 * n, `Land battle: the far woods throw ${bare ? 'no' : 'their'} shadow (tc.Battle.WoodShade ${bare ? 0 : 1}), 5 kinds of tree`]);
    // (the fight's own swing: slow over the minutes, and a little from window to window)
    const chip = 18 + 0.004 * middle + 0.06 * Math.sin(n * 2.3) + (bare ? 0 : game.chip(moves)), draw = 9 + 0.03 * Math.sin(n * 1.7) + (bare ? 0 : game.draw ?? 0);
    lines.push([7 * (n + 1), `Whole look timing: window ${n + 1}, ${bare ? 'bare' : 'base'}: ${(1000 / Math.max(chip, 16.7)).toFixed(1)} frames a second (game 7.00 ms, draw ${draw.toFixed(2)} ms, graphics chip ${chip.toFixed(2)} ms), 200 frames timed, 0 longer than 0.1 s left out`]);
  }
  const at = Date.UTC(2026, 11, 28, 4, 30, 0);
  return `${lines.sort((a, b) => a[0] - b[0]).map(([s, text]) => `[${new Date(at + 1000 * s).toISOString().replace(/^(\d+)-(\d+)-(\d+)T(\d+):(\d+):(\d+)\.(\d+)Z$/, '$1.$2.$3-$4.$5.$6:$7')}][ 12]LogTheater: Display: ${text}`).join('\n')}\n`;
}

/** The piece's own function with the launch stood in for: its words, and what it said. */
function flown(game: Game): { said: string; left: number; asked: string } {
  const room = mkdtempSync(join(tmpdir(), 'wood-shade-'));
  for (const d of ['logs', 'shots', 'o', 'tool']) mkdirSync(join(room, d), { recursive: true });
  writeFileSync(join(room, 'tool/jpg.sh'), '#!/bin/bash\n');
  chmodSync(join(room, 'tool/jpg.sh'), 0o755);
  writeFileSync(join(room, 'made.log'), played(game));
  writeFileSync(join(room, 'fn.sh'), `D="${room}"; O="${room}/o"; TC="${room}"
clean() { cat; }
fly() { echo "$*" > "$D/asked"; cp "$D/made.log" "$D/logs/$2.log"; }
${night.match(/^WOODSVIN=.+$/m)![0]}
${fn}
woodshade p "$WOODSVIN" -TheaterLandTicket=t.json; echo "left $?"`);
  // (named as if it stood beside the readers, as the night's own script does)
  const ran = spawnSync('bash', ['-c', `source "${join(room, 'fn.sh')}"`, `${tools}/night-speed.sh`], { encoding: 'utf8' });
  expect(ran.stderr).toBe('');
  const said = ran.stdout as string;
  return { said, left: +said.match(/^left (\d)/m)![1], asked: readFileSync(join(room, 'asked'), 'utf8') };
}

describe('the woods\' shadows from the general\'s height, priced inside one launch (speed-woodshade-snow, speed-woodshade-nor)', () => {
  it('flies by name only, and only in a game that has the row and its switch', () => {
    const usual = night.match(/^\[ \$# -gt 0 \] \|\| set -- (.+)$/m)![1];
    expect(usual).not.toContain('woodshade');
    expect(night).toMatch(/^#   speed-woodshade-snow 9 min BY NAME ONLY/m);
    expect(night).toMatch(/^#   speed-woodshade-nor 9 min BY NAME ONLY/m);
    expect(piece).toContain(`if ! has '"woodshade"' Release2Ship.cpp || ! has "tc.Battle.WoodShade" Battle/LandBattle.cpp; then out "$n"`);
    expect(piece).toContain('woodshade "$n" "$WOODSNOR" -TheaterLandLive=normandy-1944 -TheaterLandSeed=11');
    expect(piece).toContain('woodshade "$n" "$WOODSVIN" "-TheaterLandTicket=$O/eyes/vinnitsa-january.json"');
    // (the Mac's bash is 3.2: a case inside $( ) does not parse there)
    expect(fn).not.toMatch(/\$\([^)]*\bcase\b/);
    // (what the reader looks for is what the game writes, once the row has joined this line)
    const land: string = readFileSync(`${source}/Battle/LandBattle.cpp`, 'utf8');
    if (land.includes('tc.Battle.WoodShade')) {
      expect(land).toContain('"Land battle: %d trees of %d kinds throw their shadow from where they are drawn with none, to %.0f m, by stand-ins never seen of %.1f triangles each (woodshade)"');
      expect(land).toContain('"Land battle: the far woods throw %s shadow (tc.Battle.WoodShade %d), %d kinds of tree"');
      expect(land).toContain('TEXT("their") : TEXT("no")');
    }
    expect(land).toContain('"Land battle: placed eye %02d, still %02d at %.1f s"');
    expect(land).toContain('"Land battle: placed eye %02d rides to %.0f, %.0f, %.1f m up"');
  });

  it('stands first, then rides out and back and down and up, with room between the eyes', () => {
    const live: string = readFileSync(`${source}/Battle/LandBattleLive.cpp`, 'utf8');
    // (a placed eye is held to 200 m: higher ones would be another view than the one asked)
    expect(live).toContain('E.ToUp = FMath::Clamp(FCString::Atod(*N[11]), 0.3, 200.0);');
    for (const name of ['WOODSVIN', 'WOODSNOR']) {
      const eyes = eyesOf(name);
      expect(eyes.map((e) => e.length)).toEqual([9, 12, 12, 12, 12]);
      eyes.forEach((e, k) => {
        if (k > 0) expect(e[0]).toBeGreaterThanOrEqual(eyes[k - 1][0] + eyes[k - 1][1] + 2); // (else the game writes no "done" for the one before)
        for (const [x, y, up] of [[e[2], e[3], e[4]], ...(e.length > 9 ? [[e[9], e[10], e[11]]] : [])]) {
          expect(x > 0 && x < 3000 && y > 0 && y < 2000 && up <= 200).toBe(true);
        }
        expect(e.slice(5, 9)).toEqual(eyes[0].slice(5, 9)); // (all on one point through the general's lens)
      });
      for (const k of [1, 3]) expect([eyes[k + 1].slice(2, 5), eyes[k + 1].slice(9)]).toEqual([eyes[k].slice(9), eyes[k].slice(2, 5)]);
      // (two real seconds a battle second, and a minute or two to open: inside the launch's own limit)
      const last = eyes[4];
      expect(2 * (last[0] + last[1]) + 180).toBeLessThan(+fn.match(/timed\.sh" "\$n" (\d+) take/)![1]);
    }
  });

  it('tells a price that was put into a made-up launch, standing and moving apart, and holds it to the bar', () => {
    const { said, left, asked } = flown({ chip: (moves) => (moves ? 0.3 : 0.1) });
    expect(asked).toContain('-TheaterLandTicket=t.json -TheaterLandSide=none -TheaterLandEyes=4/76/');
    expect(asked).toContain('-TheaterR2With=woodshade -TheaterLookTime=base|bare:tc.Battle.WoodShade=0 -TheaterLookTimeSettle=3 -TheaterLookTimeMeasure=4');
    expect(said).toContain('53,975 trees of 5 kinds throw to 800 m by stand-ins of 4.0 triangles');
    expect(said).toMatch(/eye 01, riding 1000 m over the ground in 60 s, from 200 to 200 m up/);
    expect(said).toMatch(/eye 03, riding 105 m over the ground in 60 s, from 200 to 110 m up/);
    expect(said).toMatch(/^== SO, standing \(eye 00; 1\d pairs\): the chip \+0\.(09|10|11) \(0\.\d\d\), .* the bar of 0\.4 ms: HELD$/m);
    expect(said).toMatch(/^== SO, moving \(eye 01, 02, 03, 04; 1\d pairs\): the chip \+0\.(2[89]|3[012]) \(0\.\d\d\), .* the bar of 0\.6 ms: HELD$/m);
    expect(left).toBe(0);
  });

  it('says OVER for a dear one, of the chip or of a thread, and TOO NEAR TO CALL at the bar itself', () => {
    const dear = flown({ chip: (moves) => (moves ? 1.5 : 0.1) }).said;
    expect(dear).toMatch(/^== SO, standing .*: HELD$/m);
    expect(dear).toMatch(/^== SO, moving .*the chip \+1\.\d\d \(0\.\d\d\) OVER IT.*: OVER$/m);
    expect(flown({ chip: () => 0, draw: 0.9 }).said).toMatch(/^== SO, standing .*the draw thread \+0\.\d\d \(0\.\d\d\) OVER IT.*: OVER$/m);
    expect(flown({ chip: (moves) => (moves ? 0 : 0.4) }).said).toMatch(/^== SO, standing .*the chip \+0\.\d\d \(0\.\d\d\) too near to call.*: TOO NEAR TO CALL$/m);
  });

  it('says which stills show the shadows and which do not', () => {
    const stills = flown({ chip: () => 0.1 }).said.match(/stills \(eye-number\), with the woods' shadows or without: (.+)/)![1].split('; ');
    expect(stills).toHaveLength(7 + 4 * 3);
    // (windows of 7 s from the launch's first second: 8.5 s is 1.5 s into the first bare one, 32.5 s 4.5 s into one with them, 56.5 s half a second after a turn)
    expect(stills.slice(0, 3)).toEqual(['00-00 without', '00-01 with', '00-02 too soon after a turn']);
    expect(stills.filter((s: string) => s.endsWith('without')).length).toBeGreaterThan(3);
  });

  it('gives no reading, and is not marked, where the row was not laid, nothing turned or one half is missing', () => {
    const bare = flown({ chip: () => 0, laid: false });
    expect(bare.said).toContain('NO READING: THE ROW WAS NOT LAID');
    expect(bare.left).toBe(1);
    const still = flown({ chip: () => 0, turns: false });
    expect(still.said).toContain('NO READING: THE SWITCH NEVER TURNED IN THE GAME');
    expect(still.left).toBe(1);
    const half = flown({ chip: () => 0.1, eyes: eyesOf('WOODSVIN').slice(0, 1) });
    expect(half.said).toContain('== moving: NOT TOLD');
    expect(half.said).toContain('ONE HALF OF THE PRICE IS MISSING');
    expect(half.left).toBe(1);
  });

  it('has the bar the script tells', () => {
    expect(reader).toContain('BAR = {"standing": 0.4, "moving": 0.6}');
    expect(night).toContain('at most 0.4 ms a frame standing and 0.6 moving');
  });
});
