// What a row's parts cost, read inside ONE launch (the Mac's speed list, pieces speed-prints-vin and speed-marks-vin).
// A row of the ship list cannot be turned inside a launch, and two launches' frames a second differ by the fanless
// Mac's heat and by which whole refreshes of the screen a frame fell on: under some 2 ms a pair of launches says
// nothing. What a row DRAWS can be hidden inside a launch (tc.Speed.ProbeHide, by the start of a part's name). So the
// piece holds one placed eye for 72 s where the ground is scored with the vehicles' marks, hides the marks in turns
// with the launch's own picture between every two, and eyeturns.py reads each hidden window against the base windows
// beside it, inside the eye only. Flown with the land thread's row "trackprints" and as built, the difference of the
// two readings is the prints' own price. It decides nothing by itself: a measurement.
// Held here: the pieces stand last in the list and leave themselves out of a game that lacks what they need; the
// launch's words; the names the probe is given are the game's own names of the marks' meshes; the reader takes only
// windows that lie whole inside the eye, reads the game's own lines, and says so when nothing was hidden.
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
const night: string = readFileSync(`${root}/Tools/speed_night/night-speed.sh`, 'utf8');
const reader = `${root}/Tools/speed_night/eyeturns.py`;
const readerText: string = readFileSync(reader, 'utf8');
const speed: string = readFileSync(`${source}/Campaign/TheaterSpeed.cpp`, 'utf8');
const battle: string = readFileSync(`${source}/Battle/LandBattle.cpp`, 'utf8');
const look: string = readFileSync(`${source}/Look/WholeLook.cpp`, 'utf8');

/** A made-up log of the piece: windows before the eye at four times the pace, an eye of 72 s with the two settings in
 * turns (the base drifting up as the Mac warms, the hidden picture `cost` ms under the base beside it), one after. */
function madeUp(row: string, cost: number, parts = 40, done = true): string {
  const lines: string[] = [];
  let at = Date.UTC(2026, 11, 27, 4, 10, 0);
  let n = 0;
  const stamp = () => {
    const d = new Date(at);
    const two = (v: number) => String(v).padStart(2, '0');
    return `[${d.getUTCFullYear()}.${two(d.getUTCMonth() + 1)}.${two(d.getUTCDate())}-${two(d.getUTCHours())}.${two(d.getUTCMinutes())}.${two(d.getUTCSeconds())}:${String(d.getUTCMilliseconds()).padStart(3, '0')}][123]LogTheater: Display: `;
  };
  const line = (text: string) => lines.push(stamp() + text);
  const window = (name: string, chip: number, calls: number) => {
    n += 1;
    at += 4500;
    line(`Whole look timing: window ${n}, ${name}: ${(1000 / Math.max(chip, 16.67)).toFixed(1)} frames a second (game 9.10 ms, draw ${(chip - 1).toFixed(2)} ms, graphics chip ${chip.toFixed(2)} ms), 90 frames timed, 0 longer than 0.1 s left out`);
    line(`Whole look timing: sent in window ${n}, ${name}: RHI thread ${name === 'base' ? '5.00' : '4.90'} ms a frame, ${calls} draw calls`);
  };
  lines.push(`LogInit: Command Line: -windowed -TheaterLandTicket=/x/vinnitsa.json -TheaterLandSide=none -TheaterLandEyes=172/72/1355/890/4/1383/900/2.2/45 -TheaterLandEyesEvery=24 -TheaterLookTime=base|hidden:tc.Speed.ProbeHide=LandRuts+LandTorn1_ -TheaterLookTimeSettle=2.5 -TheaterLookTimeMeasure=2${row ? ` -TheaterR2With=${row}` : ''}`);
  line("Whole look timing: 2 settings read; they take turns once a ground battle's field is laid");
  line('Speed: the machine: heat moderate (2 of 4)');
  // (before the eye, the battle at four times its pace: wild readings that must not be taken)
  for (let k = 0; k < 9; k += 1) window(k % 2 === 0 ? 'base' : 'hidden', k % 2 === 0 ? 30 : 20, 3000);
  // (the eye begins in the middle of a window: that one is not whole inside it)
  at += 1000;
  line('Land battle: placed eye 00 from 172.0 s for 72 s: at 1355, 890, 4.0 m up, looking at 1383, 900');
  at -= 1000;
  for (let k = 0; k < 16; k += 1) {
    const name = k % 2 === 0 ? 'hidden' : 'base';
    const base = 22 + 0.05 * k;
    if (name === 'hidden') line(`Speed probe: tc.Speed.ProbeHide "LandRuts+LandTorn1_" hid ${parts === 0 ? 0 : parts + k} parts (0 copies); tc.Speed.ProbeNoShade "" took the shadow of 0 parts (0 copies)`);
    if (k === 8) line('Speed: the machine: heat heavy (3 of 4)');
    window(name, name === 'hidden' ? base - cost : base, name === 'base' ? 3400 : 3340);
  }
  if (done) line('Land battle: placed eye 00 done at 244.0 s: 3 stills');
  // (after the eye: not to be taken either)
  if (done) window('hidden', 10, 100);
  return `${lines.join('\n')}\n`;
}

function read(...logs: string[]): string {
  const dir = mkdtempSync(join(tmpdir(), 'eyeturns-'));
  const paths = logs.map((text: string, i: number) => {
    const p = join(dir, `run-${i}.log`);
    writeFileSync(p, text);
    return p;
  });
  const run = spawnSync('python3', ['-I', reader, ...paths], { encoding: 'utf8' });
  expect(run.status).toBe(0);
  return run.stdout as string;
}

describe('the price of a row\'s parts inside one launch (speed-prints-vin, speed-marks-vin)', () => {
  const names = night.match(/^\[ \$# -gt 0 \] \|\| set -- (.+)$/m)![1].split(' ');

  it('stands last in the night\'s list, the launch with the row first', () => {
    expect(names.slice(-2)).toEqual(['speed-prints-vin', 'speed-marks-vin']);
    expect(names).toHaveLength(25);
    expect(new Set(names).size).toBe(25);
    expect(night).toContain('twenty-five pieces');
    expect(night).toContain('about 142 minutes in all');
    expect(night).toMatch(/^#   speed-prints-vin +5 min +WHAT THE VEHICLES' MARKS COST AS REAL PRINTS/m);
    expect(night).toMatch(/^#   speed-marks-vin +5 min +the same launch with the game as built/m);
    // (a measurement: it says of itself that it decides nothing that night)
    expect(night).toContain('Decides nothing on Saturday');
  });

  it('holds one placed eye and lets the marks be hidden in turns under it', () => {
    expect(night).toContain('fly "$D/tool/timed.sh" "$n" 480 take "-TheaterLandTicket=$TICKET" -TheaterLandSide=none "-TheaterLandEyes=$eye" -TheaterLandEyesEvery=24 "-TheaterLookTime=base|hidden:tc.Speed.ProbeHide=$kinds" -TheaterLookTimeSettle=2.5 -TheaterLookTimeMeasure=2 "$@"; c=$?');
    const eye = night.match(/^MARKSEYE="([\d./]+)"; MARKS="([\w+]+)"$/m);
    expect(eye).not.toBeNull();
    const n = eye![1].split('/').map(Number);
    // (<battle s>/<seconds>/<x>/<y>/<up>/<look x>/<look y>/<look up>/<lens>, as the game reads a placed eye)
    expect(n).toHaveLength(9);
    expect(battle.includes('placed eye %02d from %.1f s for %.0f s: at %.0f, %.0f, %.1f m up, looking at %.0f, %.0f')).toBe(true);
    // (long enough for seven pairs of windows of 4.5 s, and within what the game lets an eye last)
    expect(n[1]).toBeGreaterThanOrEqual(60);
    expect(n[1]).toBeLessThanOrEqual(180);
    expect(Math.floor(n[1] / 4.5 / 2)).toBeGreaterThanOrEqual(7);
    // (a low eye that looks along the ground: the look point lower than the eye and not far, so the marks fill the picture)
    expect(n[4]).toBeLessThanOrEqual(6);
    expect(n[7]).toBeLessThan(n[4]);
    const far = Math.hypot(n[5] - n[2], n[6] - n[3]);
    expect(far).toBeGreaterThan(10);
    expect(far).toBeLessThan(80);
    // (the flown span of 24 December's noon-vin: its eye 8 stood there at 172 s and its last eye ended at 244 s)
    expect(n[0] + n[1]).toBeLessThanOrEqual(244);
  });

  it('names the marks as the game names their meshes: the hot strips and the baked pieces', () => {
    const kinds = night.match(/MARKS="([\w+]+)"$/m)![1].split('+');
    expect(kinds).toEqual(['LandRuts', 'LandTorn1_']);
    expect(battle).toContain('TEXT("LandRuts%d")');
    expect(battle).toContain('TEXT("LandTorn%d_%d_%d"), Piece->Kind, Piece->A, Piece->B');
    // (kind 1 is the tracks' marks: their sections are told as such, and only they take the marks' own shadow word)
    expect(battle).toContain('TornChanged(1, Where.Patch, Where.Section);');
    expect(battle).toContain('Baked->SetCastShadow(Piece->Kind != 1 || bRutsShade);');
    // (the probe takes a kind by the start of a part's name, several joined by a plus)
    expect(speed).toContain('HideAsked.ParseIntoArray(HideKinds, TEXT("+"), true);');
    expect(speed).toContain('PartKind.StartsWith(Start, ESearchCase::CaseSensitive)');
  });

  it('leaves itself out of a game that lacks the probe, the spaced stills or the row, and flies the second launch as built', () => {
    const piece = night.slice(night.indexOf('  speed-prints-vin|speed-marks-vin)'), night.indexOf('  *) echo "[$(date +%T)] $n: NO SUCH PIECE"'));
    expect(piece).toContain('if [ ! -e "$TICKET" ]; then out "$n" "no ticket at $TICKET"');
    expect(piece).toContain('elif ! has "tc.Speed.ProbeHide" Campaign/TheaterSpeed.cpp; then out "$n"');
    expect(piece).toContain('elif ! has "TheaterLandEyesEvery=" Battle/LandBattleLive.cpp; then out "$n"');
    expect(piece).toContain('elif has \'"trackprints"\' Release2Ship.cpp; then BESIDE=""; once "$NOW$n" eyeturns "$n" "$MARKSEYE" "$MARKS" -TheaterR2With=trackprints');
    expect(piece).toContain('else out "$n" "this game has no row trackprints yet');
    // (as built: no word for the row; the launch with the row is read first, so the difference reads "with against as built")
    expect(piece).toContain('elif [ "$n" = speed-marks-vin ]; then BESIDE=""; [ -e "$O/eyes/speed-prints-vin.log" ] && BESIDE="$O/eyes/speed-prints-vin.log"; once "$NOW$n" eyeturns "$n" "$MARKSEYE" "$MARKS"\n');
    expect(night).toContain('python3 -I "$b" ${BESIDE:+"$BESIDE"} "$O/eyes/$n.log"');
    // (and says so when the row was asked for and the prints were not drawn: the materials not built)
    expect(piece).toContain('grep -q "the vehicles\' marks as real prints" "$O/eyes/$n.log" || echo "    $n: THE PRINTS WERE NOT DRAWN');
    // (the probe is in this tree; the spaced stills and the row come with the land thread's head, so here both leave themselves out)
    expect(speed).toContain('TEXT("tc.Speed.ProbeHide")');
  });

  it('reads the game\'s own lines', () => {
    // (the window's line and the line of what was sent in it, as WholeLook.cpp writes them)
    expect(look).toContain('Whole look timing: window %d, %s: %.1f frames a second (game %.2f ms, draw %.2f ms, graphics chip %.2f ms), %d frames timed, %d longer than 0.1 s left out');
    expect(look).toContain('Whole look timing: sent in window %d, %s: RHI thread %.2f ms a frame, %.0f draw calls');
    expect(readerText).toContain('Whole look timing: window (\\d+), (.+?): ([\\d.]+) frames a second \\(game ([\\d.]+) ms, draw ([\\d.]+) ms, graphics chip ([\\d.]+) ms\\), (\\d+) frames timed, (\\d+) longer');
    expect(readerText).toContain('Whole look timing: sent in window (\\d+), (.+?): RHI thread ([\\d.]+) ms a frame, (\\d+) draw calls');
    // (a placed eye's beginning and end, as LandBattle.cpp writes them)
    expect(battle).toContain('Land battle: placed eye %02d done at %.1f s: %d stills');
    expect(readerText).toContain('Land battle: placed eye (\\d+) from ([\\d.]+) s for (\\d+) s: at ');
    expect(readerText).toContain('Land battle: placed eye (\\d+) done at ([\\d.]+) s');
    // (the probe's own count of what it hid)
    expect(speed).toContain('Speed probe: tc.Speed.ProbeHide \\"%s\\" hid %d parts (%d copies); tc.Speed.ProbeNoShade');
    expect(readerText).toContain('Speed probe: tc\\.Speed\\.ProbeHide "([^"]*)" hid (\\d+) parts \\((\\d+) copies\\)');
  });

  it('takes only the windows whole inside the eye and sets each hidden one against the base beside it', () => {
    const out = read(madeUp('trackprints', 0.6));
    expect(out).toContain('with trackprints: 1 placed eyes, 26 timed windows in the whole run (settled 2.5 s, measured 2 s)');
    // (16 windows end inside the eye; the first began before it)
    expect(out).toContain('eye 00, from 172 s of battle for 72 s (at 1355, 890, 4.0 m up, looking at 1383, 900): 15 windows whole inside it, heat 2 to 3 of 4');
    expect(out).toMatch(/base +8 windows: +\d+\.\d frames a second, graphics chip 22\.40 ms \(game 9\.1, draw 21\.4\); RHI thread 5\.00 ms, 3400 draw calls/);
    // (the base warms by 0.05 ms a window: each hidden window against the mean of its two neighbours is 0.60 all the same)
    expect(out).toMatch(/hidden +7 windows: .*the base beside it is \+0\.60 ms over it \(each: \+0\.6 \+0\.6 \+0\.6 \+0\.6 \+0\.6 \+0\.6 \+0\.6\), RHI thread \+0\.10 ms, \+60 draw calls/);
    expect(out).toContain('SO what tc.Speed.ProbeHide "LandRuts+LandTorn1_" hides (54 parts at the most) costs +0.60 ms of the chip a frame in this view, give or take 0.00 (7 pairs;');
    // (the wild windows before and after the eye are in no sum)
    expect(out).not.toMatch(/graphics chip (30|20|10)\.00 ms/);
    expect(out).not.toContain('NOTHING WAS HIDDEN');
    expect(out).not.toContain('CUT SHORT');
  });

  it('gives the row\'s own price from the two launches, and says when there is nothing to read', () => {
    const pair = read(madeUp('trackprints', 0.6), madeUp('', 0.2));
    expect(pair).toContain('run-1.log, the game as built: 1 placed eyes');
    expect(pair).toContain('== THE DIFFERENCE: trackprints +0.60 ms, as built +0.20 ms: the first costs +0.40 ms of the chip a frame more than the second in this view, give or take 0.00');
    // (the probe found no part of that name: no reading, and it says so)
    expect(read(madeUp('trackprints', 0.6, 0))).toContain('NOTHING WAS HIDDEN (the probe found no part of that name in the world): no reading');
    // (the run ended under the eye: said, and what was timed is still read)
    const cut = read(madeUp('trackprints', 0.6, 40, false));
    expect(cut).toContain('THE EYE WAS CUT SHORT');
    expect(cut).toContain('15 windows whole inside it');
    // (a log with no placed eye)
    const none = read('LogInit: Command Line: -TheaterSteps=x\n[2026.12.27-04.10.00:000][  1]LogTheater: Display: Whole look timing: window 1, base: 50.0 frames a second (game 9.10 ms, draw 19.00 ms, graphics chip 20.00 ms), 90 frames timed, 0 longer than 0.1 s left out\n');
    expect(none).toContain('NO PLACED EYE in this log');
    expect(read(madeUp('trackprints', 0.6), 'nothing\n')).toContain('== THE DIFFERENCE: not to be had');
  });
});
