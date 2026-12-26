// @ts-ignore (node's own, not typed here)
import { spawnSync } from 'node:child_process';
// @ts-ignore (node's own, not typed here)
import { existsSync, mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
// @ts-ignore (node's own, not typed here)
import { tmpdir } from 'node:os';
// @ts-ignore (node's own, not typed here)
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

/*
 * Speed, 26 December 2026: the Mac flight for the whole-game thread's tc.Speed.BordersSquares (32c3c4103 on its branch:
 * the campaign map's borders laid by squares of country, so that a province that falls turns over the lines near it and
 * not every line of the world; its own proof is tests/waste-border-squares.test.ts there). The flight is speed-borders,
 * the reader bordersquares.py: the stop of the frame in which borders are laid, and what the squares' many draws cost
 * the draw thread while the map only stands there. In the same launch, since its f1b5447a6, that thread's tc.Speed.RestSpread:
 * the rest of the table after a month's end, and at each stop of its tour (28c8a40ab), in one frame or in parts (its own proof:
 * tests/waste-rest-spread.test.ts there), and the frame that is left to the month's borders (its 553b576e1).
 *
 * Nothing here runs Unreal: the reader is tried on made-up launches of the step file, written in the game's own words
 * (those of the Mac's log of 24 December, noon-anything, and of the switch's own lines).
 */

const root = 'unreal/TheaterCommand';
const tools = `${root}/Tools/speed_night`;
const read = (file: string): string => readFileSync(`${root}/Source/TheaterCommand/${file}`, 'utf8');
const speed = read('Campaign/TheaterSpeed.cpp');
const map = read('Campaign/CampaignMapActor.cpp');
const stepper = read('Campaign/CampaignStepPlayer.cpp');
const night = readFileSync(`${tools}/night-speed.sh`, 'utf8');
const reader = readFileSync(`${tools}/bordersquares.py`, 'utf8');
const steps: string[] = readFileSync(`${tools}/month_wait/borders-squares.steps.txt`, 'utf8').split('\n').filter((l: string) => l && !l.startsWith('#'));

/** The steps as the piece lays them down in a game without tc.Speed.RestSpread: by its own sed. */
function without(): string[] {
  const cut = night.match(/\|\| \{ (sed '[^']+') "\$MONTHS\/borders-squares\.steps\.txt" > "\$O\/months\/borders-squares\.steps\.txt"/)![1];
  const ran = spawnSync('bash', ['-c', `${cut} ${tools}/month_wait/borders-squares.steps.txt`], { encoding: 'utf8' });
  return String(ran.stdout).split('\n').filter((l: string) => l && !l.startsWith('#'));
}

const war = 'load\tger-1943-09-late-war.json\tdoes';
const look = 'look-at\tBerlin far';

type How = { set?: boolean; reached?: boolean; falls?: boolean; hides?: boolean; draws?: number; stillStops?: boolean; lost?: boolean; rest?: 'none' | 'deaf' | 'half' | 'old' | 'unnamed' };

/** A made-up launch of the step file: the borders laid once in the watched month's tour and once as each month is shown. */
function flown(how: How = {}): string {
  const out: string[] = [];
  let at = Date.UTC(2026, 11, 29, 4, 10, 0), frame = 990, window = at, way = 0, rest = 0, loads = 0, runs = 0, hidden = false, month = 0;
  const stamp = (): string => `[${new Date(at).toISOString().replace(/-/g, '.').replace('T', '-').replace(/:/g, '.').replace(/\.(\d{3})Z$/, ':$1')}][${String(frame % 1000).padStart(3)}]`;
  const say = (text: string, ms = 0): void => { at += ms; out.push(`${stamp()}LogTheater: Display: ${text}`); };
  const pass = (ms: number): void => {
    for (const end = at + ms; ; ) {
      if (window + 5000 > end) { at = end; break; }
      at = window += 5000;
      // (the borders' draws: 0.05 ms at 0, more by squares; the Mac a little hotter from block to block)
      const cost = hidden ? 0 : way > 0 && (how.reached ?? true) ? (runs ? 0.15 : how.draws ?? 0.55) : 0.05;
      say(`Speed: 5.0 s, 46.3 frames a second (worst frame 51.5 ms; 4 of 236 over 33 ms, 0 of those beside the step player's look); game 12.0 ms, draw ${(8 + 0.1 * loads + cost).toFixed(2)} ms, graphics chip ${(15 + 0.2 * loads).toFixed(1)} ms`);
    }
    frame += 60;
  };
  /** The borders laid, in a frame of their own, and the long frame told in the next. */
  const laid = (stop: number, provinces: number): void => {
    at += 40; frame += 3;
    out.push(`${stamp()}LogTheater: Borders: 13399 frontier edges, 6628 region edges`);
    const squares = way > 0 && (how.reached ?? true);
    if (squares) out.push(`${stamp()}LogTheater: Borders in squares: ${provinces} provinces changed hands or shade, ${1 + provinces} of 48 sections laid again, ${17000 * (1 + provinces)} points`);
    const [ms, build, hand, points] = squares ? (how.stillStops ? [72, 4, 9, 40000] : [0, 0, 0, 0]) : [stop, 33.8, 35.6, 469082];
    frame += 1; at += 67;
    if (ms > 0) {
      say(`Speed: a long frame, ${ms} ms (game ${(ms * 0.8).toFixed(1)}, draw 6.2, graphics chip 21.5 ms); its jobs in ms (inner jobs counted in their outer ones too): PlayerTick 61.4, MapUpdate 61.2, StillModelHandOver ${hand}, BuildBorders ${build}, BordersCommit ${(build / 2).toFixed(1)}, SeasonTreesDue 9.2`);
      say('Speed: made in that frame: 6 still models handed to the draw thread (586711 points); 0 fine sheets being modelled on other threads');
      say(`Speed: still models of that frame by kind, the most points first: Borders 1 (${points} points), OverSeam 1 (75394 points), TreeSquare 4 (42235 points)`);
    }
  };
  out.push('LogInit: Command Line: -TheaterWorld -TheaterFar -TheaterSet=tc.Speed.BordersSquares=0,tc.Speed.SteadyGlide=0');
  say('Speed: tc.Speed.BordersSquares set to 0 (-TheaterSet)');
  const flying = how.rest === 'none' ? without() : steps;
  flying.forEach((step, k) => {
    const [verb, target = ''] = step.split('\t');
    if (verb === 'set') {
      const [name, value] = target.split('=');
      if (name === 'tc.Speed.BordersSquares') {
        if (!(how.set ?? true)) { say(`Steps: ${k + 1} (line ${20 + k}) set ${target}: MISSING`, 1000); return; }
        say(`Speed: ${name} set to ${value}, was ${way} (a step of the step player)`, 1000);
        way = Number(value);
      } else if (name === 'tc.Speed.RestSpread') {
        say(`Speed: ${name} set to ${value}, was ${rest} (a step of the step player)`, 1000);
        rest = how.rest === 'deaf' ? 0 : Number(value);
      } else if (name === 'tc.Speed.MapRuns') {
        say(`Speed: ${name} set to ${value}, was ${runs} (a step of the step player)`, 1000);
        runs = Number(value);
      } else {
        say(`Speed: ${name} set to ${value}, was ${hidden ? 'Borders' : ''} (a step of the step player)`, 1000);
        hidden = value !== '' && (how.hides ?? true);
        if (value) say(`Speed probe: tc.Speed.ProbeHide "${value}" hid ${hidden ? 1 : 0} parts (0 copies); tc.Speed.ProbeNoShade "" took the shadow of 0 parts (0 copies)`);
      }
    } else if (verb === 'load') {
      loads += 1;
      month = 0;
      laid(1400, 700); // (a war as it opens: every line, and no stop of play)
      while (window + 5000 <= at) window += 5000;
    } else if (verb === 'look-at') {
      pass(3000);
    } else if (verb === 'end-month') {
      if (month % 2 === 0) {
        say('Speed: the rules took 15800 ms over endMonth', 15800);
        if (target === 'watched' && (how.falls ?? true)) { laid(89, 1); pass(1500); }
        // (the tour's stops, since that thread's 28c8a40ab: each a line of its own, before its month's end is told)
        if (target === 'watched' && how.rest !== 'old') {
          for (const more of [0, 30]) {
            out.push(`${stamp()}LogTheater: A stop of the tour laid on the table, tc.Speed.RestSpread ${rest}: ` + (rest >= 2
              ? `the rest of the table in 7 frames, the longest 58 ms (the mud 48); all of it 8 frames, ${470 + more} ms: ${190 + more + loads} (the ground and the armies 185), 58 (the mud 48), 40 (the haze 38)`
              : `the rest of the table in 1 frames, the longest ${400 + more + loads} ms (the ground and the armies 200); all of it 1 frames, ${400 + more + loads} ms: ${400 + more + loads} (the ground and the armies 200)`));
          }
        }
        frame += 1;
        say('Speed: a long frame, 81 ms (game 87.8, draw 43.1, graphics chip 20.9 ms); its jobs in ms (inner jobs counted in their outer ones too): PlayerTick 60.7, AnswerStep 45.4, ShowWarRest 45.3, ShowWorks 22.1');
        if ((how.falls ?? true) && !(how.lost && loads === 3 && month > 0)) laid(target === 'watched' ? 101 : 105, 9);
        // (the game's line of a month's end, whichever way the rest was laid; a second bad month where "half" is asked)
        const slow = month === 6 && how.rest === 'half' ? 160 : 49;
        // (the frame left to the borders, named since that thread's 553b576e1: laid whole a stop of its own, by squares none)
        const borders = how.rest === 'unnamed' || how.rest === 'old' ? '' : way > 0 ? `, ${21 + loads} (the borders 5)` : `, ${75 + loads} (the borders 60)`;
        out.push(`${stamp()}LogTheater: A month laid on the table, tc.Speed.RestSpread ${rest}: ` + (rest
          ? `the rest of the table in 8 frames, the longest ${slow + loads} ms (the haze 43); all of it 11 frames, ${401 + loads} ms: 88 (the ground and the armies 61), 64 (the season 60), ${slow + loads} (the haze 43)${borders}`
          : `the rest of the table in 1 frames, the longest ${152 + loads} ms (the haze 43); all of it 4 frames, ${330 + loads} ms: 88 (the ground and the armies 61), 64 (the season 60), ${152 + loads} (the haze 43)${borders}, 26 (the save 0)`));
        while (window + 5000 <= at) window += 5000;
      }
      month += 1;
    }
    pass(1100);
    out.push(`${stamp()}LogTheater: Display: Steps: ${k + 1} (line ${20 + k}) ${verb} ${target}: DID`);
  });
  return `${out.join('\n')}\n`;
}

function told(how: How = {}): string {
  const file = join(mkdtempSync(join(tmpdir(), 'borders-')), 'speed-borders.log');
  writeFileSync(file, flown(how));
  const ran = spawnSync('python3', ['-I', `${tools}/bordersquares.py`, file], { encoding: 'utf8' });
  expect(ran.status, ran.stderr).toBe(0);
  return ran.stdout;
}

describe('the borders in squares of country: the Mac flight (speed-borders)', () => {
  it('opens one war four times in one sitting, the switch 0, 1, 1, 0, the view held four ways and two months played', () => {
    const known = new Set([...stepper.matchAll(/Verb == TEXT\("([a-z-]+)"\)/g)].map((m) => m[1]));
    for (const step of steps) expect(known.has(step.split('\t')[0]), step).toBe(true);
    const block = [war, ...Array(5).fill(look), 'set\ttc.Speed.ProbeHide=Borders', ...Array(5).fill(look), 'set\ttc.Speed.MapRuns=1', ...Array(5).fill(look), 'set\ttc.Speed.ProbeHide=', ...Array(5).fill(look), 'set\ttc.Speed.MapRuns=0',
      'end-month\twatched', 'end-month\twatched', 'close', 'end-month', 'end-month', 'close'];
    const cut = (some: string[]): string[][] => some.join('\n').split(/\nset\ttc\.Speed\.BordersSquares=[^\n]*\n/).map((b) => b.split('\n'));
    expect(cut(without())).toEqual([block, block, block, block]);
    // (and two months more, the rest of the table in one frame in one and in parts in the other, turned round in every second opening: each
    // month twice each way, once with either kind of borders; the second with its tour, for the stops)
    const tail = (way: number): string[] => [`set\ttc.Speed.RestSpread=${way}`, 'end-month', 'end-month', 'close', `set\ttc.Speed.RestSpread=${2 - way}`, 'end-month\twatched', 'end-month\twatched', 'close', 'set\ttc.Speed.RestSpread=0'];
    expect(cut(steps)).toEqual([[...block, ...tail(0)], [...block, ...tail(2)], [...block, ...tail(0)], [...block, ...tail(2)]]);
    expect(steps.filter((l) => l.startsWith('set\ttc.Speed.BordersSquares')).map((l) => l.split('=')[1])).toEqual(['1', '1', '0']);
    // (the borders' own part, by the name the probe asks for: its start, without the owner's)
    expect(map).toMatch(/BorderMesh = [^\n]*TEXT\("Borders"\)/);
  });

  it('flies it in one launch, by its name only, and only in a game that has all it needs', () => {
    expect(night).toMatch(/^#   speed-borders     16 min BY NAME ONLY \(26 Dec\)/m);
    expect(night.match(/^\[ \$# -gt 0 \] \|\| set -- .*$/m)![0]).not.toContain('speed-borders');
    const fn = night.slice(night.indexOf('\nborders() {'), night.indexOf('\npiece() { local n='));
    expect(fn.match(/\bfly /g)).toHaveLength(1);
    expect(fn).toContain('-TheaterR2RowsAsShipped -TheaterWorld -TheaterFar "-TheaterSet=tc.Speed.BordersSquares=0,tc.Speed.SteadyGlide=0${BQMORE:+,$BQMORE}"');
    expect(fn).toContain('has "tc.Speed.RestSpread" Campaign/CampaignPlayerController.cpp && m=16 || {');
    expect(fn).toMatch(/NO READING"\*\) echo "[^"]*not marked[^"]*"; c=1;; esac/);
    const piece = night.slice(night.indexOf('  speed-borders) if'), night.indexOf('  speed-leanpieces) if'));
    expect(piece).toContain('if ! has "tc.Speed.BordersSquares" Campaign/CampaignMapActor.cpp; then out "$n"');
    for (const file of ['borders-squares.steps.txt', 'ger-1943-09-late-war.json.gz']) {
      expect(piece).toContain(`elif [ ! -e "$MONTHS/${file}" ]; then out "$n"`);
      expect(existsSync(`${tools}/month_wait/${file}`), file).toBe(true);
    }
    expect(piece).toContain('else once "$NOW$n" borders "$n"; fi;;');
  });

  it("reads the game's own lines", () => {
    expect(map).toContain('TEXT("Borders: %d frontier edges, %d region edges")');
    expect(speed).toContain('still models of that frame by kind, the most points first: ');
    expect(speed).toContain('if (DeltaSeconds > 0.0334f || Ms(Longest) > 20.0)');
    expect(map).toContain('THEATER_SPEED_SCOPE(BuildBorders);');
    expect(reader).toContain("OWN_JOBS = ('BuildBorders', 'StillModelHandOver')");
    // (where the switch is in the tree: its own line, and the bar's one number)
    if (map.includes('tc.Speed.BordersSquares')) {
      expect(map).toContain('TEXT("Borders in squares: %d provinces changed hands or shade, %d of %d sections laid again, %d points")');
      expect(map).toContain('void ACampaignMapActor::SquareBorderEdges()');
    }
  });

  it('tells the stops gone, the war\'s opening in no figure, and what the draws cost while the map stands still', () => {
    const out = told();
    expect(out).toContain('(block 1 at 0, block 2 at 1, block 3 at 1, block 4 at 0)');
    expect(out).toContain('block 1, the switch at 0: 2 months ended, the borders laid 3 times after the war had opened');
    expect(out).toContain('in 3 of them the frame was a stop of 50 ms or more (89, 101, 105); 0 in a frame of 33 ms or less');
    expect(out).toContain('points of borders and copies over the seam handed to the chip in those long frames: 544476');
    expect(out).toContain('by squares: 1 to 9 provinces changed, 2 to 10 of 48 sections laid again, 34000 to 170000 points (the middle laying: 170000)');
    expect(out).toContain("(beside them, the month's last step, ShowWarRest: 45 in a frame of 88, 45 in a frame of 88 ms)");
    expect(out).toContain('the middle of each block: 69 ms at 0, 0 at 1: SPARES 69 ms');
    expect(out).toContain('== STOPS OF 50 ms OR MORE AS THE BORDERS ARE LAID, two months: 3 at 0, 0 at 1: THEY ARE GONE');
    expect(out).toContain('== WHILE THE MAP STANDS STILL, tc.Speed.MapRuns 0: the borders cost the draw thread 0.05 ms a frame at 0, 0.55 at 1: COSTS 0.50 ms MORE WITH THE SWITCH');
    expect(out).toContain("THE SQUARES' DRAWS SHOW (0.50 ms a frame, 0.3 is the bar): larger squares, one number in SquareBorderEdges");
    expect(out).toContain('tc.Speed.MapRuns 1: the borders cost the draw thread 0.05 ms a frame at 0, 0.15 at 1: COSTS 0.10 ms MORE WITH THE SWITCH');
    expect(out).not.toContain('1400');
    // (the rest of the table: each month beside itself, and nothing of those two months in the borders' figures)
    expect(out).toContain('   month 1 at 0: 1 frames, the longest 153 ms (the haze), all of the month\'s picture 331 ms');
    expect(out).toContain('   month 1, the longest frame: 153 and 155 ms at 0, 51 and 53 at 2: SPARES 102 ms; the whole picture 331 and 333 at 0, 403 and 405 at 2');
    expect(out).toContain("== THE STOP AFTER A MONTH'S END: SHORTER IN EVERY MONTH (the longest frame of any month 156 ms at 0, 53 at 2)");
    // (the borders' own frame, in none of the rest's figures: a stop where they are laid whole, whichever way the rest is laid)
    expect(out).toContain('== BESIDE IT, THE FRAME LEFT TO THE MONTH\'S BORDERS, by tc.Speed.BordersSquares: 76 to 79 ms at 0 (the borders 60), 23 to 24 ms at 1 (the borders 5): A STOP OF ITS OWN AT 0, AND NONE AT 1: the two switches belong together');
    // (the stops of December's tour: at 0 a stop is one frame, at 2 the ground and the armies are its longest)
    expect(out).toContain('   month 2 at 0: 2 stops, the longest frame of each 402, 432 ms, all of each 402, 432 ms');
    expect(out).toContain('   month 2, the longest frame of a stop, the middle one of each opening: 417 and 419 ms at 0, 206 and 208 at 2: SPARES 211 ms');
    expect(out).not.toContain('NO READING');
  });

  it('says so where the draws do not show, where the stops stay, and where a month laid the borders once less', () => {
    const cheap = told({ draws: 0.2 });
    expect(cheap).not.toContain("THE SQUARES' DRAWS SHOW");
    expect(cheap.match(/under the bar of 0\.3 ms a frame/g)).toHaveLength(2);
    expect(told({ stillStops: true })).toContain('3 at 0, 3 at 1: NO FEWER: look at what else those frames did');
    expect(told({ lost: true })).toContain('the borders were laid another number of times from block to block, 3, 3, 2, 3');
    expect(told({ hides: false })).toContain('== WHILE THE MAP STANDS STILL: NO PRICE, the probe hid no part in block 1, 2, 3, 4');
  });

  it('leaves the rest of the table out in a game without that switch, and says where it did not hold or did not help', () => {
    const bare = told({ rest: 'none' });
    expect(bare).not.toContain('THE REST OF THE TABLE');
    expect(bare).not.toContain('THE STOPS OF THE TOUR');
    expect(told({ rest: 'old' })).toContain('(tc.Speed.RestSpread 2): NOT TOLD: no stop has a line in the log');
    expect(told({ rest: 'unnamed' })).toContain("(the borders' own frame has no name in those lines: a game without the whole-game thread's 553b576e1)");
    expect(bare).toContain('== STOPS OF 50 ms OR MORE AS THE BORDERS ARE LAID, two months: 3 at 0, 0 at 1: THEY ARE GONE');
    expect(told({ rest: 'deaf' })).toContain('(tc.Speed.RestSpread): NO READING: the switch did not hold both ways');
    expect(told({ rest: 'half' })).toContain("== THE STOP AFTER A MONTH'S END: SHORTER IN 1 OF 2 MONTHS: look at the parts named above");
    const pages = read('Campaign/CampaignPlayerController.cpp');
    if (pages.includes('tc.Speed.RestSpread')) {
      expect(pages.replace('TEXT("%s laid on the table, tc.Speed.RestSpread', 'TEXT("A month laid on the table, tc.Speed.RestSpread')).toContain('TEXT("A month laid on the table, tc.Speed.RestSpread %d: the rest of the table in %d frames, the longest %.0f ms (%s %.0f); all of it %d frames, %.0f ms: %s")');
    }
  });

  it('gives no reading where the switch was not set, did not reach the borders, or no province fell', () => {
    expect(told({ set: false })).toContain('NO READING: the log has no step that set the switch');
    expect(told({ reached: false })).toContain('NO READING: THE SWITCH DID NOT REACH THE BORDERS');
    expect(told({ falls: false })).toContain('NO READING: no borders were laid after the war had opened at 0');
  });
});
