// What snow torn into mud costs on the Mac (the land thread's row snowmud, 25 December 2026, on as a repair). The row
// adds no part: the ground's one paint works the rags and clods out dot by dot and asks one of its numbers whether to
// (the fields' FieldHow begins with 1.25 in place of snow's 1), so tc.Speed.ProbeHide has nothing to hide. The speed
// thread's tc.Speed.ProbePaint turns that number inside one fight, only where it is the row's own, and night-speed.sh's
// pieces speed-snowmud-orel, speed-snowthaw-orel and speed-snowbare-orel fly Orel's ticket under two placed eyes: in
// January's deep snow, in April's thin snow (the same ticket with its month changed, a copy), and once without the row.
// Held here: the pieces fly by name only and only in a game that has the probe and the row; the probe's word says
// where it applies, so a field with no snow is never given any; its reading is proved without the engine; the game's
// lines are the ones the reader reads; the reader finds a cost put into made-up launches with its error, says NO
// READING where the look was not laid, where no snow lies, where the probe is silent or its word unread, and sets two
// launches side by side as a check and not as a price.
// @ts-ignore (node's own modules: the test reads the night's script from the tree and runs the reader)
import { spawnSync } from 'node:child_process';
// @ts-ignore
import { existsSync, mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

const tools = 'unreal/TheaterCommand/Tools/speed_night';
const source = 'unreal/TheaterCommand/Source/TheaterCommand';
const night: string = readFileSync(`${tools}/night-speed.sh`, 'utf8');
const speed: string = readFileSync(`${source}/Campaign/TheaterSpeed.cpp`, 'utf8');
const fn = night.slice(night.indexOf('paintturns() {'), night.indexOf('\n# the rules begun before the campaign table'));
const piece = night.slice(night.indexOf('  speed-snowmud-orel|speed-snowthaw-orel|speed-snowbare-orel) if'), night.indexOf('  speed-rulesahead) if'));
const names: string[] = night.match(/^\[ \$# -gt 0 \] \|\| set -- (.+)$/m)![1].split(' ');
const word = night.match(/SNOWWORD="([^"]+)"/)![1];
const eyes = night.match(/SNOWEYES="([^"]+)"/)![1];

interface How {
  /** What FieldHow begins with in the launch: 1.25 the row's snow, 1 snow without it, 0 no snow. */
  x: number;
  /** What the paint's work costs the chip under each eye, ms. */
  costs: number[];
  /** The whole launch's own level, ms (two launches differ by the Mac's heat). */
  level?: number;
  /** 'silent': a game whose probe writes nothing; 'unread': the probe does not read its word. */
  probe?: 'silent' | 'unread';
  row?: boolean;
}

/** A made-up log of one launch: the two eyes one after the other, base and plain in turns as the game takes them. */
function madeUp(how: How): string {
  const lines: string[] = [];
  let at = Date.UTC(2026, 11, 28, 4, 30, 0);
  let n = 0;
  const stamp = (): string => {
    const d = new Date(at);
    const two = (v: number): string => String(v).padStart(2, '0');
    return `[${d.getUTCFullYear()}.${two(d.getUTCMonth() + 1)}.${two(d.getUTCDate())}-${two(d.getUTCHours())}.${two(d.getUTCMinutes())}.${two(d.getUTCSeconds())}:${String(d.getUTCMilliseconds()).padStart(3, '0')}][123]LogTheater: Display: `;
  };
  const line = (text: string): void => {
    lines.push(stamp() + text);
  };
  const row = how.row === false ? '-TheaterR2Without=snowmud' : '-TheaterR2With=snowmud';
  lines.push(`LogInit: Command Line: -windowed -TheaterLandTicket=/x/orel-january.json -TheaterLandSide=none -TheaterLandEyes=${eyes} -TheaterLandEyesEvery=24 -TheaterLookTime=base|plain:tc.Speed.ProbePaint=${word} -TheaterLookTimeSettle=2.5 -TheaterLookTimeMeasure=2 ${row}`);
  line("Whole look timing: 2 settings read; they take turns once a ground battle's field is laid");
  line('Speed: the machine: heat moderate (2 of 4)');
  const each = eyes.split(',').map((e) => e.split('/'));
  each.forEach((e, k) => {
    at += 1000;
    line(`Land battle: placed eye ${String(k).padStart(2, '0')} from ${Number(e[0]).toFixed(1)} s for ${e[1]} s: at ${e[2]}, ${e[3]}, ${Number(e[4]).toFixed(1)} m up, looking at ${e[5]}, ${e[6]}`);
    for (let w = 0; w < 16; w += 1) {
      const plain = w % 2 === 1;
      if (plain && how.probe === 'unread') line(`Speed probe: tc.Speed.ProbePaint "${word}" is not read ("${word}" gives no value after a colon): nothing is laid`);
      else if (plain && how.probe !== 'silent') {
        line(how.x === 1.25
          ? `Speed probe: tc.Speed.ProbePaint "${word}": FieldHow made (1.000, 0.600, 2.200, 0.160) on 2 paints, the first of which had (1.250, 0.600, 2.200, 0.160), and 0 more are left as they are`
          : `Speed probe: tc.Speed.ProbePaint "${word}": FieldHow changed on no paint (2 were told it and are left as they are, the first with (${how.x.toFixed(3)}, 0.600, 2.200, 0.160): the look it asks for is not laid here)`);
      } else if (!plain && w > 0 && how.x === 1.25 && !how.probe) {
        line('Speed probe: 2 of 2 paints have their numbers back as the game told them (0 laid after the first walk, 0 laid again; 0 the game told anew, left)');
      }
      at += 4500;
      n += 1;
      // (the Mac warming under the eye, and a swing of its own that pairs do not share: it falls on both settings alike)
      const turned = plain && how.x === 1.25 && !how.probe;
      const chip = (how.level ?? 17) + 0.02 * w + [0.04, 0.03, -0.03, -0.04, 0.01, 0.02, -0.02, -0.01][w % 8] + (how.x === 1.25 && !turned ? how.costs[k] : 0);
      line(`Whole look timing: window ${n}, ${plain ? 'plain' : 'base'}: ${(1000 / Math.max(chip, 16.67)).toFixed(1)} frames a second (game 6.10 ms, draw 13.50 ms, graphics chip ${chip.toFixed(2)} ms), 88 frames timed, 0 longer than 0.1 s left out`);
    }
    line(`Land battle: placed eye ${String(k).padStart(2, '0')} done at ${(Number(e[0]) + Number(e[1])).toFixed(1)} s: 3 stills`);
  });
  return `${lines.join('\n')}\n`;
}

function reads(...logs: Array<[string, string]>): string {
  const dir = mkdtempSync(join(tmpdir(), 'snow-mud-'));
  const paths = logs.map(([name, text]) => {
    writeFileSync(join(dir, name), text);
    return join(dir, name);
  });
  const run = spawnSync('python3', ['-I', `${tools}/paintturns.py`, ...paths], { encoding: 'utf8' });
  expect(run.status, String(run.stderr)).toBe(0);
  return String(run.stdout);
}

describe("what snow torn into mud costs: the paint's number turned inside one fight", () => {
  it('flies by name only, and only in a game that has the probe, the row and the ticket', () => {
    for (const each of ['speed-snowmud-orel', 'speed-snowthaw-orel', 'speed-snowbare-orel']) {
      expect(names).not.toContain(each);
      expect(night).toContain(`#   ${each} 5 min`);
    }
    expect(piece.indexOf('has "tc.Speed.ProbePaint" Campaign/TheaterSpeed.cpp')).toBeGreaterThan(0);
    expect(piece.indexOf(`has '"snowmud"' Release2Ship.cpp`)).toBeGreaterThan(piece.indexOf('has "tc.Speed.ProbePaint"'));
    expect(piece.indexOf('[ ! -e "$S/orel-january.json" ]')).toBeGreaterThan(piece.indexOf(`has '"snowmud"'`));
    // (every launch comes after the four questions)
    expect(piece.indexOf('once "$NOW$n" paintturns')).toBeGreaterThan(piece.indexOf('[ ! -e "$S/orel-january.json" ]'));
    expect(piece.match(/out "\$n"/g)).toHaveLength(5);
    expect(piece.match(/once "\$NOW\$n" paintturns/g)).toHaveLength(3);
    expect(piece).toContain('BESIDE="" once "$NOW$n" paintturns "$n" "$S/orel-january.json" -TheaterR2With=snowmud');
    expect(piece).toContain('SNOWBARE=1 once "$NOW$n" paintturns "$n" "$S/orel-january.json" -TheaterR2Without=snowmud');
  });

  it("makes April of the ticket in a copy beside the logs, and flies nothing where the month was not changed", () => {
    expect(piece).toContain(`sed 's/"January 1943"/"April 1943"/' "$S/orel-january.json" > "$O/eyes/orel-april.json"`);
    expect(piece).toContain(`if grep -q '"April 1943"' "$O/eyes/orel-april.json" && ! grep -q '"January 1943"' "$O/eyes/orel-april.json"; then BESIDE="" once "$NOW$n" paintturns "$n" "$O/eyes/orel-april.json" -TheaterR2With=snowmud`);
    // (the land thread's own file is read, never written)
    expect(piece).not.toMatch(/>\s*"\$S\//);
    expect(night).not.toMatch(/sed -i[^\n]*orel-january/);
  });

  it('turns the number only where it is the row own value, under two eyes held long enough for seven pairs each', () => {
    expect(word).toBe('FieldHow.x:1@1.25');
    expect(fn).toContain('fly "$D/tool/timed.sh" "$n" 480 take "-TheaterLandTicket=$ticket" -TheaterLandSide=none "-TheaterLandEyes=$SNOWEYES" -TheaterLandEyesEvery=24 "-TheaterLookTime=base|plain:tc.Speed.ProbePaint=$SNOWWORD" -TheaterLookTimeSettle=2.5 -TheaterLookTimeMeasure=2 "$@"; c=$?');
    const each = eyes.split(',').map((e) => e.split('/').map(Number));
    expect(each).toHaveLength(2);
    // (a window is 4.5 real seconds: seventeen in 40 battle seconds, which last twice as long; the general's height, then a man's)
    for (const e of each) expect((2 * e[1]) / 4.5).toBeGreaterThanOrEqual(14);
    expect(each[0][4]).toBeGreaterThanOrEqual(50);
    expect(each[1][4]).toBeLessThanOrEqual(4);
    // (the second eye begins after the first has ended, with the six seconds the game wants before an eye)
    expect(each[1][0]).toBeGreaterThanOrEqual(each[0][0] + each[0][1] + 6);
    // (the launch is not marked without a price, and the one without the row not where the row was laid after all)
    expect(fn).toContain(`*) echo "    $n: no price of the row from this launch: not marked, to be flown again once the cause is known"; c=1;;`);
    expect(fn).toContain('THE ROW WAS LAID in the launch that should have none (-TheaterR2Without=snowmud did not hold)');
  });

  it("has the probe in the game: a paint's own numbers only, put back as the game told them, and the reader's lines", () => {
    expect(speed).toContain('TEXT("tc.Speed.ProbePaint")');
    expect(speed.indexOf('TickProbePaint(FPlatformTime::Seconds());')).toBeGreaterThan(speed.indexOf('TickProbe(World, FPlatformTime::Seconds());'));
    // (a paint that only has the number from its parent is not the look's: the instance's own list is asked)
    expect(speed).toContain('Paint->VectorParameterValues.FindByPredicate(');
    expect(speed).toContain('Alive->SetVectorParameterValue(Each.Number, Each.Was);');
    expect(speed).toContain('if (Is && Is->ParameterValue.Equals(Each.Laid, 1.e-6f))');
    // (as it comes it does nothing at all)
    expect(speed).toContain('if (Asked.IsEmpty() && PaintLaid.IsEmpty())\n\t\t{\n\t\t\treturn; // (as it comes: nothing asked and nothing to put back)');
    for (const said of [
      ' %s made (%.3f, %.3f, %.3f, %.3f) on %d paints, the first of which had (%.3f, %.3f, %.3f, %.3f), and %d more are left as they are;',
      ' %s changed on no paint (%d were told it and are left as they are, the first with (%.3f, %.3f, %.3f, %.3f): the look it asks for is not laid here);',
      'Speed probe: tc.Speed.ProbePaint \\"%s\\" is not read (%s): nothing is laid',
      'Speed probe: %d of %d paints have their numbers back as the game told them (%d laid after the first walk, %d laid again; %d the game told anew, left)',
      'Speed probe: tc.Speed.ProbePaint \\"%s\\":%s',
    ]) {
      expect(speed).toContain(said);
    }
  });

  it("reads the probe's word as proved without the engine", () => {
    const compiler: string = String(spawnSync('sh', ['-c', 'command -v c++ || command -v g++ || command -v clang++'], { encoding: 'utf8' }).stdout).trim();
    if (!compiler) return; // (no compiler here: the proof runs where there is one)
    const out = mkdtempSync(join(tmpdir(), 'probe-paint-'));
    // @ts-ignore (node's own, not typed here)
    const run = spawnSync('bash', ['unreal/TheaterCommand/Tools/probe_paint/run.sh'], { encoding: 'utf8', env: { ...process.env, CXX: compiler, PROBE_PAINT_OUT: out } });
    expect(run.status, String(run.stdout) + String(run.stderr)).toBe(0);
    expect(String(run.stdout)).toContain('all checks passed');
    expect(String(run.stdout)).toContain('no snow is laid on a field that has none');
    expect(String(run.stdout)).not.toContain('FAIL');
  }, 120000);

  it('finds a cost put into a launch under each eye, and none where none was put in', () => {
    const thin = reads(['thaw.log', madeUp({ x: 1.25, costs: [0.5, 0.9] })]);
    expect(thin).toContain('the probe laid "FieldHow.x:1@1.25" 16 times; the last: FieldHow made (1.000, 0.600, 2.200, 0.160) on 2 paints, the first of which had (1.250, 0.600, 2.200, 0.160)');
    const found = [...thin.matchAll(/SO the paint's work for this look costs ([+-][\d.]+) ms of the chip a frame in this view, give or take ([\d.]+) \((\d+) pairs/g)];
    expect(found).toHaveLength(2);
    expect(Math.abs(Number(found[0][1]) - 0.5)).toBeLessThan(0.05);
    expect(Math.abs(Number(found[1][1]) - 0.9)).toBeLessThan(0.05);
    for (const f of found) {
      expect(Number(f[2])).toBeLessThan(0.05);
      expect(Number(f[3])).toBeGreaterThanOrEqual(7);
    }
    expect(thin).toMatch(/== SO the look's paint work costs the chip, ms a frame: eye 00 \+0\.(49|5\d) \(give or take 0\.0\d\), eye 01 \+0\.(89|9\d) \(give or take 0\.0\d\); the dearest view runs \+\d\.\d frames a second without it\n/);
    expect(thin).not.toContain('NO READING');
    const deep = reads(['deep.log', madeUp({ x: 1.25, costs: [0, 0] })]);
    expect(deep).toContain('in 2 of 2 views it is under twice its own error: no price to be told from nothing there');
    expect(deep).not.toContain('NO READING');
  });

  it('says NO READING where the look is not laid, where no snow lies, where the probe is silent and where its word is not read', () => {
    const bare = reads(['bare.log', madeUp({ x: 1, costs: [0, 0], row: false })]);
    expect(bare).toContain('== NO READING of the paint\'s work: the probe changed no paint in 16 tries (2 paints were told FieldHow and have (1.000, 0.600, 2.200, 0.160)): the look is not laid in this launch, both settings are one picture');
    expect(bare).not.toContain("SO the paint's work");
    // (every window is then the launch's own picture: sixteen under each eye)
    expect(bare.match(/as it is {3}16 windows/g)).toHaveLength(2);
    const green = reads(['april.log', madeUp({ x: 0, costs: [0, 0] })]);
    expect(green).toContain('(2 paints were told FieldHow and have (0.000, 0.600, 2.200, 0.160))');
    expect(green).toContain('== NO READING');
    expect(reads(['old.log', madeUp({ x: 1.25, costs: [0.5, 0.5], probe: 'silent' })])).toContain("== NO READING of the paint's work: the log has no 'Speed probe: tc.Speed.ProbePaint' line: a game without the probe, or a launch that never set it");
    expect(reads(['odd.log', madeUp({ x: 1.25, costs: [0.5, 0.5], probe: 'unread' })])).toContain('== NO READING of the paint\'s work: the probe did not read its word "FieldHow.x:1@1.25"');
  });

  it('sets the launch without the row beside the one with it as a check, eye for eye, and calls it no price', () => {
    const both = reads(['speed-snowmud-orel.log', madeUp({ x: 1.25, costs: [0.1, 0.2] })], ['speed-snowbare-orel.log', madeUp({ x: 1, costs: [0, 0], row: false, level: 17.6 })]);
    const pairs = [...both.matchAll(/== TWO LAUNCHES under eye (\d\d): graphics chip ([\d.]+) ms a frame with the look \(speed-snowmud-orel\.log, heat 2 of 4\) and ([\d.]+) without it \(speed-snowbare-orel\.log, heat 2 of 4\): ([+-][\d.]+) ms/g)];
    expect(pairs).toHaveLength(2);
    // (the second launch ran 0.6 ms warmer: the pair says the row saves half a millisecond, which is the Mac's heat)
    expect(Number(pairs[0][4])).toBeLessThan(-0.4);
    expect(both).toContain('under some 2 ms this says nothing. The turns above are the price; this is the check that nothing large hides outside them');
    // (either order of the two logs gives the same sides)
    const turned = reads(['speed-snowbare-orel.log', madeUp({ x: 1, costs: [0, 0], row: false, level: 17.6 })], ['speed-snowmud-orel.log', madeUp({ x: 1.25, costs: [0.1, 0.2] })]);
    expect([...turned.matchAll(/with the look \(speed-snowmud-orel\.log/g)]).toHaveLength(2);
    expect(reads(['a.log', madeUp({ x: 1.25, costs: [0.1, 0.2] })], ['b.log', madeUp({ x: 1.25, costs: [0.1, 0.2] })])).toContain('== TWO LAUNCHES: not set side by side: the look was turned in both');
  });

  it("asks the row's own number, where the tree has the row", () => {
    const ship: string = readFileSync(`${source}/Release2Ship.cpp`, 'utf8');
    if (!ship.includes('TEXT("snowmud")')) return; // (this branch does not hold the land thread's row yet: read where both are joined)
    const field: string = readFileSync(`${source}/Battle/LandField.cpp`, 'utf8');
    const battle: string = readFileSync(`${source}/Battle/LandBattle.cpp`, 'utf8');
    expect(field).toContain('Out.How[0] = static_cast<float>(static_cast<int>(Out.Over)) + (G.bSnowMud ? 0.25f : 0.0f);');
    expect(battle).toContain('Made->SetVectorParameterValue(TEXT("FieldHow"), FLinearColor(Map.How[0], Map.How[1], Map.How[2], Map.How[3]));');
  });
});
