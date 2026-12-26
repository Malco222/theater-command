// What the woods out to the skyline cost on the Mac (the Mac's speed list, pieces speed-crowns-nor and speed-crowns-pro,
// and the stand-in trio speed-far1-nor, speed-far0-nor, speed-far2-nor).
// The land thread's row "farcrowns" (ON as a repair since 25 December) lets every tree stand on past the trees' reach,
// to 3,200 m, as some 25 plain triangles: a further level of the trees' own instanced components, laid with the field.
// The land thread and the Mac update manager hold it to a bar: it stays ON only if the Mac loses at most 2 frames a
// second with it. Two launches cannot settle a bar that fine on a fanless Mac (the heat between two launches is as
// large), the probe cannot hide a level of a component by name, and a row cannot be turned inside a launch. So the
// land thread wrote a live switch (tc.Battle.FarCrowns: 0 pulls every tree's reach back to where it ends without the
// row) and the piece turns it under the hill eye a battle opens with, the launch's own picture between every two;
// eyeturns.py gives the frames a second gained without the far crowns WITH THEIR OWN ERROR, which is what the bar asks.
// Where a game has the row and not the switch, three launches fly instead (on, off, on again) and eyetrio.py reads
// them: the drift between the two launches with the row is the heat's share and bounds what the three can say.
// Held here: the pieces' places in the list, their launch words, that each leaves itself out of a game that lacks what
// it needs (the row and the switch come with the land thread's head, so in this tree all of them do), and both readers
// on made-up logs. Nothing here judges the row: a measurement for the one who does.
// @ts-ignore (node's own modules: the test reads the 3D game's sources from the tree and runs the readers)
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
const turns = `${root}/Tools/speed_night/eyeturns.py`;
const trio = `${root}/Tools/speed_night/eyetrio.py`;
const trioText: string = readFileSync(trio, 'utf8');
const look: string = readFileSync(`${source}/Look/WholeLook.cpp`, 'utf8');
const ship: string = readFileSync(`${source}/Release2Ship.cpp`, 'utf8');

/** A made-up log of one launch under the hill eye: `names` take turns in windows of `step` s, each drawing `fps(name, k)`
 * frames a second; wild windows before the eye (the battle at four times its pace) and one after it. */
function madeUp(words: string, names: string[], fps: (name: string, k: number) => number, step = 5, crowns = true, count = 24): string {
  const lines: string[] = [];
  let at = Date.UTC(2026, 11, 27, 5, 0, 0);
  let n = 0;
  const stamp = () => {
    const d = new Date(at);
    const two = (v: number) => String(v).padStart(2, '0');
    return `[${d.getUTCFullYear()}.${two(d.getUTCMonth() + 1)}.${two(d.getUTCDate())}-${two(d.getUTCHours())}.${two(d.getUTCMinutes())}.${two(d.getUTCSeconds())}:${String(d.getUTCMilliseconds()).padStart(3, '0')}][123]LogTheater: Display: `;
  };
  const line = (text: string) => lines.push(stamp() + text);
  const window = (name: string, rate: number) => {
    n += 1;
    at += step * 1000;
    line(`Whole look timing: window ${n}, ${name}: ${rate.toFixed(1)} frames a second (game 6.20 ms, draw 9.00 ms, graphics chip ${(1000 / rate - 2).toFixed(2)} ms), 110 frames timed, 0 longer than 0.1 s left out`);
    line(`Whole look timing: sent in window ${n}, ${name}: RHI thread 2.00 ms a frame, ${name === 'near' ? 2100 : 2300} draw calls`);
  };
  lines.push(`LogInit: Command Line: -windowed -TheaterLandLive=normandy-1944 -TheaterLandEyes=2/120/1400/1130/70/1200/1380/2/55 -TheaterLandEyesEvery=24 ${words} -TheaterLookTimeSettle=${step - 2} -TheaterLookTimeMeasure=2 -game`);
  line(`Whole look timing: ${names.length} settings read; they take turns once a ground battle's field is laid`);
  if (crowns) line('Land battle: 61234 trees stand on past 1200 m, to 3200 m, as plain far crowns of 25 triangles each (farcrowns)');
  line('Speed: the machine: heat moderate (2 of 4)');
  window(names[0], 20);
  at += 1000;
  line('Land battle: placed eye 00 from 2.0 s for 120 s: at 1400, 1130, 70.0 m up, looking at 1200, 1380');
  at -= 1000;
  for (let k = 0; k < count; k += 1) {
    const name = names[k % names.length];
    if (name === 'near') line('Land battle: the trees drawn to 1200 m (tc.Battle.FarCrowns 0), 412 meshes');
    window(name, fps(name, k));
  }
  line('Land battle: placed eye 00 done at 122.0 s: 5 stills');
  window(names[0], 12);
  return `${lines.join('\n')}\n`;
}

function run(reader: string, ...logs: string[]): string {
  const dir = mkdtempSync(join(tmpdir(), 'crowns-'));
  const paths = logs.map((text: string, i: number) => {
    const p = join(dir, ['one', 'two', 'three'][i] + '.log');
    writeFileSync(p, text);
    return p;
  });
  const out = spawnSync('python3', ['-I', reader, ...paths], { encoding: 'utf8' });
  expect(out.status).toBe(0);
  return out.stdout as string;
}

describe('what the far crowns cost, read for a bar of 2 frames a second (speed-crowns-nor, speed-crowns-pro)', () => {
  const names = night.match(/^\[ \$# -gt 0 \] \|\| set -- (.+)$/m)![1].split(' ');
  const fn = night.slice(night.indexOf('crowns() {'), night.indexOf('fartrio() {'));
  const piece = night.slice(night.indexOf('  speed-crowns-nor|speed-crowns-pro|speed-crowns2k-nor)'), night.indexOf('  speed-far1-nor|speed-far0-nor|speed-far2-nor)'));

  it('stands second in the night\'s list, its stand-in trio straight after it, Prokhorovka far down', () => {
    expect(names.slice(0, 6)).toEqual(['speed-size-tula', 'speed-crowns-nor', 'speed-far1-nor', 'speed-far0-nor', 'speed-far2-nor', 'speed-hold60-vin']);
    expect(names.indexOf('speed-crowns-pro')).toBeGreaterThan(names.indexOf('speed-spikes-pro'));
    expect(night).toMatch(/^#   speed-crowns-nor, speed-crowns-pro +3 min each +WHAT THE WOODS OUT TO THE SKYLINE COST/m);
    expect(night).toMatch(/^#   speed-far1-nor, speed-far0-nor, speed-far2-nor +2 min each +the same question where the game has no live switch/m);
    // (it says whose bar it is, and that it judges nothing)
    expect(night).toContain('it stays ON only if the Mac loses at most 2 FRAMES A SECOND with it');
    expect(night).toContain('the Mac update manager judges by it, not this script');
    expect(fn).toContain('(this script judges no row)');
  });

  it('turns the land thread\'s live switch under the hill eye, unbilled, the row on by its trial word', () => {
    expect(fn).toContain('fly "$D/tool/timed.sh" "$n" 480 take "-TheaterLandLive=$live" "-TheaterLandScript={OUT}" "-TheaterLandEyes=$eye" -TheaterLandEyesEvery=24 -TheaterR2With=farcrowns "-TheaterLookTime=base|near:$CROWNVAR=0" -TheaterLookTimeSettle=3 -TheaterLookTimeMeasure=2 "$@"; c=$?');
    expect(night).toContain('CROWNVAR="tc.Battle.FarCrowns"; CROWNFILE="Battle/LandBattle.cpp";');
    // (no bill: a billed run's frames a second are not the game's, and the bar is in frames a second)
    expect(fn).not.toContain('csvGpuStats');
    expect(fn).not.toContain('price "$n"');
    // (the settings go back to what the launch made them between two windows, so "base" is the far crowns drawn)
    expect(look).toContain('Between two windows every setting any of them names goes back to what the launch made it');
    // (the trial word is the ship list's own)
    expect(ship).toContain('TheaterR2With=');
    for (const [name, x, y, up, lx, ly] of [['CROWNSNOR', 1400, 1130, 70, 1200, 1380], ['CROWNSPRO', 1200, 300, 120, 1200, 820]] as Array<[string, number, number, number, number, number]>) {
      const eye = night.match(new RegExp(`${name}="([\\d./]+)"`))![1].split('/').map(Number);
      // (battle second, seconds, x, y, height, look x, look y, the look point's height, lens: the land thread's hills)
      expect(eye).toEqual([2, 120, x, y, up, lx, ly, 2, 55]);
      // (the switch works from battle second 0 on, not in the setup step; an eye lasts 180 s at the most)
      expect(eye[0]).toBeGreaterThanOrEqual(0);
      expect(eye[1]).toBeLessThanOrEqual(180);
      // (windows of 3 s settled and 2 s measured: ten pairs or more whole inside the eye)
      expect(Math.floor(eye[1] / 5 / 2)).toBeGreaterThanOrEqual(10);
      // (a high eye that looks out over the field: the look point far off and well under the eye, the skyline in the picture)
      const far = Math.hypot(lx - x, ly - y);
      expect(far).toBeGreaterThan(250);
      const down = (Math.atan2(up - 2, far) * 180) / Math.PI;
      expect(down).toBeGreaterThan(5);
      expect(down).toBeLessThan(18);
    }
    expect(piece).toContain('elif [ "$n" = speed-crowns-pro ]; then once "$NOW$n" crowns "$n" prokhorovka-1943 "$CROWNSPRO"');
    expect(piece).toContain('else once "$NOW$n" crowns "$n" normandy-1944 "$CROWNSNOR"; fi;;');
    // (the far crowns' shorter reach, the first thing to try over the bar: the same launch, by its name only)
    expect(piece).toContain('elif [ "$n" = speed-crowns2k-nor ]; then once "$NOW$n" crowns "$n" normandy-1944 "$CROWNSNOR" -TheaterLandFarTreesTo=2000');
    expect(names).not.toContain('speed-crowns2k-nor');
    expect(night).toContain('speed-crowns2k-nor, by its name only and not in the night\'s list, is the same launch with');
  });

  it('leaves itself out of a game without the row, the spaced stills or the switch, and says when nothing was turned', () => {
    expect(piece).toContain('if ! has \'"farcrowns"\' Release2Ship.cpp; then out "$n" "this game has no row farcrowns yet');
    expect(piece).toContain('elif ! has "TheaterLandEyesEvery=" Battle/LandBattleLive.cpp; then out "$n"');
    expect(piece).toContain('elif ! has "$CROWNVAR" "$CROWNFILE"; then out "$n" "this game has no live switch $CROWNVAR for the far crowns');
    // (the row and the switch come with the land thread's head; a tree that has them names them as this script reads them)
    const battle = readFileSync(`${source}/Battle/LandBattle.cpp`, 'utf8');
    if (battle.includes('FarCrowns')) {
      expect(ship).toContain('"farcrowns"');
      expect(battle).toContain('TEXT("tc.Battle.FarCrowns")');
      expect(battle).toContain('Land battle: the trees drawn to %.0f m (tc.Battle.FarCrowns %d)');
      expect(battle).toMatch(/Land battle: %d trees stand on past %\.0f m, to %\.0f m/);
    }
    expect(fn).toContain('THE FAR CROWNS WERE NOT LAID');
    expect(fn).toContain('c2=$(grep -c \'Land battle: the trees drawn to\' "$D/logs/$n.log")');
    expect(fn).toContain('if [ "$c2" -lt 2 ]; then echo "    $n: THE SWITCH $CROWNVAR ACTED $c2 TIMES');
    expect(fn).toContain('both settings are the same picture, no reading');
    expect(fn).toContain('names no console variable');
    expect(fn).toContain('python3 -I "$b" "$O/eyes/$n.log"');
  });

  it('reads the frames a second gained without the far crowns with their own error', () => {
    // (the far crowns cost 1.5 frames a second at first and 0.9 later, the Mac slowing by 0.05 a window as it warms)
    const out = run(turns, madeUp('-TheaterR2With=farcrowns -TheaterLookTime=base|near:tc.Battle.FarCrowns=0', ['near', 'base'], (name: string, k: number) => 57 - 0.05 * k + (name === 'near' ? (k < 12 ? 1.5 : 0.9) : 0)));
    expect(out).toContain('with farcrowns: 1 placed eyes, 26 timed windows in the whole run (settled 3 s, measured 2 s); asked: base|near:tc.Battle.FarCrowns=0');
    expect(out).toContain('eye 00, from 2 s of battle for 120 s (at 1400, 1130, 70.0 m up, looking at 1200, 1380): 23 windows whole inside it');
    expect(out).toMatch(/base +12 windows: +56\.\d frames a second/);
    const so = out.split('\n').find((l: string) => l.includes('SO what "near" leaves out costs'));
    expect(so).toBeDefined();
    // (eleven near windows with a base on either side or one: the mean of 1.5 and 0.9, and an error that is not nothing)
    const m = so!.match(/\((\d+) pairs; \+(\d\.\d) frames a second without it, give or take (\d\.\d)\)$/);
    expect(m).not.toBeNull();
    expect(Number(m![1])).toBe(11);
    expect(Number(m![2])).toBeGreaterThanOrEqual(1.1);
    expect(Number(m![2])).toBeLessThanOrEqual(1.3);
    expect(Number(m![3])).toBeGreaterThan(0);
    expect(Number(m![3])).toBeLessThanOrEqual(0.2);
    // (the wild windows before and after the eye are in no sum)
    expect(out).not.toMatch(/ (20|12)\.0 frames a second/);
  });
});

describe('the same from three launches where the game has no live switch (speed-far1-nor, speed-far0-nor, speed-far2-nor)', () => {
  const fn = night.slice(night.indexOf('fartrio() {'), night.indexOf('MARKSEYE="'));
  const piece = night.slice(night.indexOf('  speed-far1-nor|speed-far0-nor|speed-far2-nor)'), night.indexOf('  speed-shells-nor|speed-spikes-nor|speed-shells-pro|speed-spikes-pro)'));

  it('flies the row on, off and on again under the same eye, two settings that change nothing in turns', () => {
    expect(fn).toContain('fly "$D/tool/timed.sh" "$n" 480 take "-TheaterLandLive=$live" "-TheaterLandScript={OUT}" "-TheaterLandEyes=$eye" -TheaterLandEyesEvery=24 "$word" "-TheaterLookTime=base|same" -TheaterLookTimeSettle=0.5 -TheaterLookTimeMeasure=2; c=$?');
    expect(piece).toContain('elif [ "$n" = speed-far0-nor ]; then once "$NOW$n" fartrio "$n" normandy-1944 "$FARNOR" -TheaterR2Without=farcrowns speed-far1-nor speed-far0-nor speed-far2-nor');
    expect(piece).toContain('else once "$NOW$n" fartrio "$n" normandy-1944 "$FARNOR" -TheaterR2With=farcrowns speed-far1-nor speed-far0-nor speed-far2-nor; fi;;');
    expect(night.match(/FARNOR="([\d./]+)"/)![1]).toBe('2/75/1400/1130/70/1200/1380/2/55');
    // (the game times windows as soon as two settings are asked, whether or not they name a variable)
    expect(look).toContain('if (!Each.Split(TEXT(":"), &Set.Name, &Vars))');
    expect(look).toContain('if (LookTimeSets.Num() < 2)');
    // (only where the game has the row and not the switch: with the switch the one launch prices it)
    expect(piece).toContain('elif has "$CROWNVAR" "$CROWNFILE"; then out "$n" "this game has the live switch $CROWNVAR: speed-crowns-nor prices the far crowns inside one launch"');
    expect(piece).toContain('if ! has \'"farcrowns"\' Release2Ship.cpp; then out "$n"');
    // (read once all three have flown, the launches named to the reader in their order)
    expect(fn).toContain('the three are read once $one, $two and $three have all flown');
    expect(fn).toContain('python3 -I "$b" "$O/eyes/$one.log" "$O/eyes/$two.log" "$O/eyes/$three.log"');
    expect(fn).toContain('THE FAR CROWNS WERE LAID in the launch that should have none');
  });

  it('reads the game\'s own lines', () => {
    expect(look).toContain('Whole look timing: window %d, %s: %.1f frames a second (game %.2f ms, draw %.2f ms, graphics chip %.2f ms), %d frames timed, %d longer than 0.1 s left out');
    expect(trioText).toContain('Whole look timing: window (\\d+), (.+?): ([\\d.]+) frames a second \\(game ([\\d.]+) ms, draw ([\\d.]+) ms, graphics chip ([\\d.]+) ms\\), (\\d+) frames timed, (\\d+) longer');
    expect(trioText).toContain('Land battle: placed eye (\\d+) from ([\\d.]+) s for (\\d+) s: at ');
    expect(trioText).toContain('Land battle: placed eye (\\d+) done at ([\\d.]+) s');
  });

  const flight = (word: string, rate: number, crowns: boolean) => madeUp(`${word} -TheaterLookTime=base|same`, ['base', 'same'], (_name: string, k: number) => rate + (k % 4 === 0 ? 0.4 : -0.1), 2.5, crowns, 28);

  it('gives the price against the mean of the two launches with the row, and the drift between them as the heat\'s share', () => {
    const out = run(trio, flight('-TheaterR2With=farcrowns', 56.0, true), flight('-TheaterR2Without=farcrowns', 58.5, false), flight('-TheaterR2With=farcrowns', 55.4, true));
    expect(out).toContain('one.log, two.log, three.log: the row on, off and on again under the same placed eye');
    expect(out).toContain('one.log: 61234 trees stand on from 1200 m to 3200 m');
    expect(out).toContain('eye 00, from 2 s of battle for 120 s (at 1400, 1130, 70.0 m up, looking at 1200, 1380):');
    expect(out).toMatch(/one\.log \(with farcrowns\): 27 windows, +56\.0 frames a second give or take 0\.\d/);
    expect(out).toMatch(/two\.log \(without farcrowns\): 27 windows, +58\.5 frames a second/);
    expect(out).toContain('the two launches WITH the row differ by -0.6 frames a second');
    // (58.5 less the mean of 56.0 and 55.4)
    expect(out).toMatch(/SO WITHOUT THE ROW the Mac draws \+2\.8 frames a second, give or take 0\.\d, and the chip takes -0\.\d\d ms a frame, give or take 0\.\d\d/);
    expect(out).not.toContain('it is no price');
    expect(out).not.toContain('WERE NOT LAID');
    // (the wild windows before and after the eye are in no sum)
    expect(out).not.toMatch(/ (20|12)\.0 frames a second/);
  });

  it('says when the heat between the launches is larger than the row, and when a launch was not what its word asked', () => {
    const small = run(trio, flight('-TheaterR2With=farcrowns', 56.0, true), flight('-TheaterR2Without=farcrowns', 56.3, false), flight('-TheaterR2With=farcrowns', 54.2, true));
    expect(small).toContain('the two launches WITH the row differ by -1.8 frames a second');
    expect(small).toMatch(/SO WITHOUT THE ROW the Mac draws \+1\.2 frames a second/);
    expect(small).toContain('(under the drift of 1.8 it is no price: the three only say the row costs no more than about 1.8 frames a second in this view)');
    const wrong = run(trio, flight('-TheaterR2With=farcrowns', 56.0, false), flight('-TheaterR2Without=farcrowns', 56.3, true), flight('-TheaterR2With=farcrowns', 54.2, true));
    expect(wrong).toContain('one.log: THE FAR CROWNS WERE NOT LAID in a launch that should have them');
    expect(wrong).toContain('two.log: THE FAR CROWNS WERE LAID in the launch that should have none');
    // (fewer than three logs: its own words, and no reading)
    const none = spawnSync('python3', ['-I', trio], { encoding: 'utf8' });
    expect(none.status).toBe(2);
    expect(none.stdout as string).toContain('eyetrio.py <with-1 log> <without log> <with-2 log>');
  });
});

// The graphics thread counted Saturday's tree in the cloud (25 December, /mnt/project-files/art-waste/reports/saturday-looks.md):
// Normandy is the row's light case. Farmland with spruce woods has about twice its far crowns in one picture (Vinnitsa in July:
// 13,600 in the long view, 285,000 triangles more; 17,200 at man height, 501,000 more). speed-crowns-vin prices that case the
// same way, in a function of its own so that not a word of Normandy's launch changes on the eve of its night.
describe('the far crowns where they weigh most (speed-crowns-vin)', () => {
  const names = night.match(/^\[ \$# -gt 0 \] \|\| set -- (.+)$/m)![1].split(' ');
  const fn = night.slice(night.indexOf('crownsvin() {'), night.indexOf('\n# the far trees in leaves against the old solids'));
  const piece = night.slice(night.indexOf('  speed-crowns-vin) if'), night.indexOf('  speed-crowns-nor|speed-crowns-pro|speed-crowns2k-nor)'));
  const word = (name: string): string => night.match(new RegExp(`(?:^|; )${name}="([^"]+)"`, 'm'))![1];

  it('flies by name only, one launch of the ticket with nobody in command, and only in a game with the row and its live switch', () => {
    expect(names).not.toContain('speed-crowns-vin');
    expect(night).toMatch(/^#   speed-crowns-vin  4 min  BY NAME ONLY \(25 Dec\)  THE SAME WHERE THE FAR CROWNS WEIGH MOST/m);
    expect(fn.length).toBeGreaterThan(400);
    expect(fn.match(/\bfly /g)).toHaveLength(1);
    // (the turns are Normandy's own: the row on by its trial word, the switch 0 in turns, settled 3 s since the trees are drawn anew at a change)
    expect(fn).toContain('take "-TheaterLandTicket=$TICKET" -TheaterLandSide=none "-TheaterLandEyes=$CROWNSVIN" -TheaterLandEyesEvery=24 -TheaterR2With=farcrowns "-TheaterLookTime=base|near:$CROWNVAR=0" -TheaterLookTimeSettle=3 -TheaterLookTimeMeasure=2; c=$?');
    expect(piece).toContain('if ! has \'"farcrowns"\' Release2Ship.cpp; then out "$n"');
    expect(piece).toContain('elif ! has "$CROWNVAR" "$CROWNFILE"; then out "$n" "this game has no live switch $CROWNVAR for the far crowns: no price of them inside one launch"');
    expect(piece).toContain('elif [ -e "$TICKET" ]; then once "$NOW$n" crownsvin "$n"; else out "$n" "no ticket at $TICKET"; fi;;');
    expect(fn).toContain('(this script judges no row)');
  });

  it('holds the long view that was counted and then the count\'s film shot at man height, one after the other inside the fight', () => {
    const eyes = word('CROWNSVIN').split(',').map((e) => e.split('/').map(Number));
    expect(eyes).toHaveLength(2);
    // (the long view: Normandy's own place and gaze, which the count took to every field)
    const nor = word('CROWNSNOR').split('/').map(Number);
    expect(eyes[0].slice(2)).toEqual(nor.slice(2));
    // (the count's film shot B: 1530/1010, 2.2 m over the ground, looking at 1480/1030 at 1.2 m, a 40 degree lens)
    expect(eyes[1].slice(2)).toEqual([1530, 1010, 2.2, 1480, 1030, 1.2, 40]);
    // (ten pairs an eye: a window is 5 real seconds, and a battle second lasts two; the second eye begins after the first is done; Vinnitsa's fight ends at second 256)
    expect(eyes[0][1]).toBe(50);
    expect(eyes[1][1]).toBe(50);
    expect(eyes[1][0]).toBeGreaterThanOrEqual(eyes[0][0] + eyes[0][1] + 4);
    expect(eyes[1][0] + eyes[1][1]).toBeLessThanOrEqual(246);
  });

  it('ends unmarked where the far crowns were not laid or the switch did not act', () => {
    expect(fn).toContain('grep -q "trees stand on past" "$D/logs/$n.log" || { echo "    $n: THE FAR CROWNS WERE NOT LAID');
    expect(fn).toMatch(/THE FAR CROWNS WERE NOT LAID[^\n]*no reading"; c=1; \}/);
    expect(fn).toMatch(/if \[ "\$c2" -lt 2 \]; then echo "    \$n: THE SWITCH \$CROWNVAR ACTED \$c2 TIMES[^\n]*no reading"; c=1\n/);
    expect(fn.trimEnd().endsWith('return $c; }')).toBe(true);
  });
});

// The graphics thread redrew the far trees for the update after Saturday's (576f442dc, 26 December): a trunk and three
// crossed cards of leaves, 9 triangles, for a solid of 25 to 50. Fewer triangles, more see-through dots: only the Mac can
// weigh the two. speed-fartrees-snow, -vin and -nor carry both kinds in one launch and turn three pictures: the new trees,
// none, and the old solids. Functions and words of their own: Saturday's flights keep every word of theirs.
describe('the far trees in leaves against the old solids (speed-fartrees-snow, speed-fartrees-vin, speed-fartrees-nor)', () => {
  const names = night.match(/^\[ \$# -gt 0 \] \|\| set -- (.+)$/m)![1].split(' ');
  const fn = night.slice(night.indexOf('\nfartrees() {'), night.indexOf('\n# the same where the game has no live switch: one launch of three'));
  const piece = night.slice(night.indexOf('  speed-fartrees-snow|speed-fartrees-vin|speed-fartrees-nor)'), night.indexOf('  speed-crowns-nor|speed-crowns-pro|speed-crowns2k-nor)'));
  const word = (name: string): string => night.match(new RegExp(`(?:^|; )${name}="([^"]+)"`, 'm'))![1];

  it('flies by name only, both kinds in one launch, and only in a game that carries both', () => {
    for (const name of ['speed-fartrees-snow', 'speed-fartrees-vin', 'speed-fartrees-nor']) {
      expect(names).not.toContain(name);
      expect(night).toMatch(new RegExp(`^#   ${name} +\\d min BY NAME ONLY \\(26 Dec\\)`, 'm'));
    }
    expect(fn.match(/\bfly /g)).toHaveLength(1);
    expect(fn).toContain('-TheaterR2With=farcrowns -TheaterLandFarSolids "-TheaterLookTime=base|near:$CROWNVAR=0|solid:$CROWNVAR=2" -TheaterLookTimeSettle=3 -TheaterLookTimeMeasure=2; c=$?');
    expect(piece).toContain('if ! has "TheaterLandFarSolids" "$CROWNFILE"; then out "$n" "this game\'s far trees come in one kind');
    expect(piece).toContain('elif [ "$n" = speed-fartrees-nor ]; then once "$NOW$n" fartrees "$n" "$CROWNSNOR" -TheaterLandLive=normandy-1944 "-TheaterLandScript={OUT}"');
    // (the baseline stands between every two others, so each kind has the new trees on either side of it)
    expect(look).toContain('the baseline between every two others (A B A C A D A B ...)');
    const battle = readFileSync(`${source}/Battle/LandBattle.cpp`, 'utf8');
    if (battle.includes('TheaterLandFarSolids')) expect(battle).toContain('Land battle: the trees drawn to %.0f m (tc.Battle.FarCrowns %d)');
    // (Saturday's own flights ask for neither)
    const old = night.slice(night.indexOf('\ncrowns() {'), night.indexOf('\n# the far trees in leaves against the old solids'));
    expect(old).toContain('crownsvin() {');
    expect(old).not.toContain('FarSolids');
  });

  it('holds the two eyes of speed-crowns-vin long enough for eight pairs of each kind, inside the fight', () => {
    const eyes = word('FARTREESVIN').split(',').map((e) => e.split('/').map(Number));
    const vin = word('CROWNSVIN').split(',').map((e) => e.split('/').map(Number));
    expect(eyes.map((e) => e.slice(2))).toEqual(vin.map((e) => e.slice(2)));
    // (a window is 5 real seconds, a battle second lasts two; four windows hold one pair of each kind)
    for (const [, secs] of eyes) expect(Math.floor((secs * 2) / 5 / 4)).toBeGreaterThanOrEqual(8);
    expect(eyes[1][0]).toBeGreaterThanOrEqual(eyes[0][0] + eyes[0][1] + 4);
    expect(eyes[1][0] + eyes[1][1]).toBeLessThanOrEqual(246);
  });

  it('makes January of the June ticket by its date alone, and says so where it can\'t', () => {
    expect(piece).toContain('sed \'s/"June 1944"/"January 1944"/\' "$TICKET" > "$O/eyes/vinnitsa-january.json"');
    expect(piece).toContain('if grep -q \'"January 1944"\' "$O/eyes/vinnitsa-january.json"; then once');
    expect(piece).toContain('names no \\"June 1944\\" to make January of');
    const ticket: string = readFileSync(`${root}/Tools/land_fix/scenes/vinnitsa.json`, 'utf8');
    expect(ticket.match(/"June 1944"/g)).toHaveLength(1);
    expect(JSON.parse(ticket.replace('"June 1944"', '"January 1944"')).ticket.date).toBe('January 1944');
  });

  it('ends unmarked where the trees were not laid or either switch did not act', () => {
    expect(fn).toMatch(/THE FAR TREES WERE NOT LAID[^\n]*no reading"; c=1; \}/);
    expect(fn).toContain('if [ "$none" -lt 2 ] || [ "$old" -lt 2 ]; then echo "    $n: THE SWITCH $CROWNVAR DID NOT ACT AS ASKED');
    expect(fn.trimEnd().endsWith('return $c; }')).toBe(true);
  });

  it('tells what none saves, and what the new trees cost over the old', () => {
    expect(fn).toContain('python3 -I "$b" "--instead=solid:the old solid trees" "$O/eyes/$n.log"');
    // (none: 2 frames a second more; the old solids: 1 more, so the new trees are the dearer)
    const log = madeUp('-TheaterR2With=farcrowns -TheaterLookTime=base|near:tc.Battle.FarCrowns=0|solid:tc.Battle.FarCrowns=2', ['base', 'near', 'base', 'solid'], (name: string) => 50 + (name === 'near' ? 2 : name === 'solid' ? 1 : 0), 5, true, 48);
    const dir = mkdtempSync(join(tmpdir(), 'fartrees-'));
    const path = join(dir, 'speed-fartrees-nor.log');
    writeFileSync(path, log);
    const read = (...words: string[]): string => {
      const out = spawnSync('python3', ['-I', turns, ...words, path], { encoding: 'utf8' });
      expect(out.status).toBe(0);
      return out.stdout as string;
    };
    const out = read('--instead=solid:the old solid trees');
    // (1000/50 - 1000/52 = 0.77 ms, 1000/50 - 1000/51 = 0.39 ms)
    expect(out).toMatch(/SO what "near" leaves out costs \+0\.7\d ms of the chip a frame in this view, give or take 0\.0\d \(1[12] pairs; \+2\.0 frames a second without it, give or take 0\.0\)/);
    expect(out).toMatch(/SO the launch's own picture costs \+0\.39 ms of the chip a frame over the old solid trees in this view, give or take 0\.0\d \(1[12] pairs; \+1\.0 frames a second with those, give or take 0\.0\)/);
    // (without the word it reads as before)
    expect(read()).toMatch(/SO what "solid" leaves out costs \+0\.39 ms of the chip a frame in this view/);
  });
});
