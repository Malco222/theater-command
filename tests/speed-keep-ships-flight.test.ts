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
 * Speed, 25 December 2026: the Mac flight that prices the map graphics thread's tc.Speed.KeepShips (a fleet made again
 * keeps the ships that stand there; 08ede14fc on claude/project-thread-e1kzau). The switch itself is not in this tree
 * until the branches are joined: what stands here is the flight, speed-keepships.
 *
 * It is the pieces' flight (tests/speed-pieces-spread-flight.test.ts) with another switch and another war: one launch,
 * the war opened four times, the switch 0, 1, 1, 0 set by a step before each opening. New in it is a view held still,
 * eight looks at one place in a row, for the draw thread's ms a frame: without the switch a fleet at sea is handed to
 * the draw thread every frame. The reader takes the five seconds' lines that lie wholly inside that stretch.
 *
 * Mended on 26 December: a fleet whose ships are the same as before is not made again when a war is opened, and half of
 * them are the same after two months, so blocks 2 to 4 would have shown ships of the way before. Another war is opened
 * between two blocks (that its fleets clear the table is held in tests/speed-deck-planes-flight.test.ts).
 *
 * Nothing here runs Unreal: the reader is tried on made-up logs written in the game's own words.
 */

const root = 'unreal/TheaterCommand';
const tools = `${root}/Tools/speed_night`;
const read = (file: string): string => readFileSync(`${root}/Source/TheaterCommand/${file}`, 'utf8');
const speed: string = read('Campaign/TheaterSpeed.cpp');
const stepper: string = read('Campaign/CampaignStepPlayer.cpp');
const night: string = readFileSync(`${tools}/night-speed.sh`, 'utf8');
const reader: string = readFileSync(`${tools}/piecesspread.py`, 'utf8');
const steps: string[] = readFileSync(`${tools}/month_wait/keep-ships.steps.txt`, 'utf8').split('\n').filter((l: string) => l && !l.startsWith('#'));

type How = { same?: boolean; set?: boolean; looks?: number; pace?: number; other?: boolean };

/** A made-up launch of the step file in the game's own words: a view held still and the same two months in every block. */
function flown(how: How = {}): string {
  const out: string[] = [];
  let at = Date.UTC(2026, 11, 28, 4, 10, 0), window = at;
  const stamp = (): string => `[${new Date(at).toISOString().replace(/-/g, '.').replace('T', '-').replace(/:/g, '.').replace(/\.(\d{3})Z$/, ':$1')}][ 12]`;
  const say = (text: string, ms = 16): void => { at += ms; out.push(`${stamp()}LogTheater: Display: ${text}`); };
  const long = (game: number, jobs: Record<string, number>, runs: [number, number]): void => {
    say(`Speed: a long frame, ${Math.min(Math.round(game), 400)} ms (game ${game.toFixed(1)}, draw 16.0, graphics chip 15.0 ms); its jobs in ms (inner jobs counted in their outer ones too): ${Object.entries(jobs).sort((a, b) => b[1] - a[1]).map(([n, v]) => `${n} ${v.toFixed(1)}`).join(', ')}`, game);
    say(`Speed: jobs of that frame run more than once: BuildPiece ${runs[0]} times (the longest ${runs[1].toFixed(1)} ms)`, 0);
  };
  // (time passes in a view: a five seconds' line whenever five seconds are full)
  const pass = (ms: number, draw: number): void => {
    const end = at + ms;
    while (window + 5000 <= end) {
      window += 5000;
      at = window;
      out.push(`${stamp()}LogTheater: Display: Speed: 5.0 s, ${(1000 / (draw + 0.2)).toFixed(1)} frames a second (worst frame 51.5 ms; 4 of 236 over 33 ms, 0 of those beside the step player's look); game 12.0 ms, draw ${draw.toFixed(1)} ms, graphics chip 16.9 ms`);
      out.push(`${stamp()}LogTheater: Display: Speed: RHI thread 0.0 ms a frame (none: its work is in the draw thread's time)`);
    }
    at = end;
  };
  let way = 0, loads = 0, month = 0, looks = 0;
  out.push('LogInit: Command Line: -TheaterWorld -TheaterFar -TheaterSet=tc.Speed.KeepShips=0,tc.Speed.PiecesSpread=0,tc.Speed.SteadyGlide=0');
  say('Speed: tc.Speed.KeepShips set to 0 (-TheaterSet)');
  say('Speed: tc.Speed.PiecesSpread set to 0 (-TheaterSet)');
  for (let k = 0; k < steps.length; k += 1) {
    const [verb, target = ''] = steps[k].split('\t');
    const kept = way > 0 && !how.same;
    if (verb === 'set') {
      if (!(how.set ?? true)) { say(`Steps: ${k + 1} (line ${13 + k}) set ${target}: MISSING`, 1200); continue; }
      const was = way;
      way = Number(target.split('=')[1]);
      say(`Speed: ${target.split('=')[0]} set to ${way}, was ${was} (a step of the step player)`, 1000);
    } else if (verb === 'load' && target.startsWith('sui-')) {
      // (the war between two blocks: laid too, and dearer here than the block's own, so that a reader that took it would show)
      long(2900, { LayOutWar: 2900, ShowArmies: 480, ShowFleets: 12, BuildPiece: 700 }, [290, 11.9]);
    } else if (verb === 'load') {
      loads += 1;
      month = 0;
      looks = 0;
      const first = loads === 1 ? 2100 : 900;
      long(first + 527, { LayOutWar: first + 527, ShowArmies: 480, ShowFleets: 96, BuildPiece: 527 }, [310, 11.8]);
      window = at;
    } else if (verb === 'look-at') {
      looks += 1;
      if (looks > (how.looks ?? 8)) continue;
      // (a block whose looks went to another place: its five seconds lie in no stretch of London's)
      if (how.other && loads === 2 && looks === 1) { pass(how.pace ?? 3500, 30); say(`Steps: ${k + 1} (line ${13 + k}) look-at Tokyo far: DID`, 1100); continue; }
      pass(how.pace ?? 3500, (kept ? 19.0 : 21.3) + 0.1 * loads);
    } else if (verb === 'end-month') {
      if (month % 2 === 0) {
        const m = month / 2;
        say(`Speed: the rules took ${15800 - 7000 * m} ms over endMonth`, 16000);
        if (m === 0) {
          say('Tour near him: stop 1 of 1 (JAP), the war as it stood then laid and the eye sent on, calmly', 2200);
          const game = 342 + loads - (kept ? 18 : 0);
          long(game, { ShowWar: game - 30, ShowArmies: 150, ShowFleets: kept ? 9 : 27, BuildPiece: 102 - (kept ? 18 : 0), SetHolders: 100 }, [60, kept ? 4.1 : 9.6]);
        }
        say(`Tour near him: over after ${m === 0 ? 1 : 0} of ${m === 0 ? 1 : 0} stops, the month's last picture laid and the eye sent home, calmly`, 2400);
        const game = 756 + 2 * loads - (kept ? 41 : 0);
        long(game, { ShowWar: game - 130, PlayerTick: 300, ShowArmies: 334, ShowFleets: kept ? 21 : 62, FinishMonth: 290, BuildPiece: 306 - (kept ? 41 : 0), ShowWarRest: 185, SetHolders: 107 }, [180, kept ? 4.1 : 9.8]);
        say('Speed: ms a frame (jobs inside others are counted in both): PlayerTick 3.10 (worst 300.0), ShowArmies 1.20 (worst 334.0), BuildPiece 1.00 (worst 306.0)', 3000);
      }
      month += 1;
    }
    say(`Steps: ${k + 1} (line ${13 + k}) ${verb} ${target}: DID`, 1100);
  }
  return `${out.join('\n')}\n`;
}

function told(how: How = {}, words: string[] = ['--switch=tc.Speed.KeepShips']): string {
  const dir = mkdtempSync(join(tmpdir(), 'ships-'));
  writeFileSync(join(dir, 'speed-keepships.log'), flown(how));
  const ran = spawnSync('python3', ['-I', `${tools}/piecesspread.py`, ...words, join(dir, 'speed-keepships.log')], { encoding: 'utf8' });
  expect(ran.status, ran.stderr).toBe(0);
  return ran.stdout;
}

describe('a fleet made again keeps the ships that stand there: the Mac flight (speed-keepships)', () => {
  it('opens the war four times in one sitting, the switch 0, 1, 1, 0 set before each opening, a view held still each time', () => {
    const verbs = steps.map((l) => l.split('\t')[0]);
    const known = new Set([...stepper.matchAll(/Verb == TEXT\("([a-z-]+)"\)/g)].map((m) => m[1]));
    for (const v of verbs) expect(known.has(v), v).toBe(true);
    const war = 'load\tusa-1942-03-landings-on.json\tdoes', between = 'load\tsui-1944-03-late-war.json\tdoes';
    expect(steps.filter((l) => l.startsWith('load\t'))).toEqual([war, between, war, between, war, between, war]);
    expect(steps.filter((l) => l.startsWith('set\t'))).toEqual(['set\ttc.Speed.KeepShips=1', 'set\ttc.Speed.KeepShips=1', 'set\ttc.Speed.KeepShips=0']);
    // (a piece takes the switch up when it is next made: it is set first and the war opened next, never in the middle of one)
    // (...and the war between stands before it, so that no fleet of the block before is left on the table)
    steps.forEach((l, k) => { if (l.startsWith('set\t')) expect([steps[k - 1], steps[k + 1]]).toEqual([between, war]); });
    const month = ['end-month\twatched', 'end-month\twatched', 'close'];
    const block = [war, ...Array(8).fill('look-at\tLondon far'), ...month, ...month];
    const blocks = steps.join('\n').split(/\nset\t[^\n]*\n/).map((b) => b.split('\n'));
    expect(blocks).toHaveLength(4);
    blocks.forEach((b, k) => expect(b).toEqual(k < 3 ? [...block, between] : block));
    // (the war is the Pacific run's, in the game's tree; a look stays at its place: "look-at" goes there and stays)
    expect(existsSync(`${root}/Tools/pacific_run/saves/usa-1942-03-landings-on.json.gz`)).toBe(true);
    expect(existsSync(`${tools}/month_wait/sui-1944-03-late-war.json.gz`)).toBe(true);
    expect(stepper).toContain('bLook = !bPan;');
    expect(stepper).toContain('if (bLook && Clock < 15.0f)');
  });

  it('reads the view held still from the five seconds\' lines the game writes', () => {
    // (the game's line, filled in, is taken by the reader's pattern)
    const line = speed.match(/TEXT\("(Speed: %\.1f s, %\.1f frames a second \(worst frame %\.1f ms; %d of %d over 33 ms, %d of those beside the step player's look\); game %\.1f ms, draw %\.1f ms, graphics chip %\.1f ms)"\)/);
    expect(line).not.toBeNull();
    const values = ['5.0', '47.0', '51.5', '14', '236', '0', '12.0', '21.3', '16.9'];
    let k = 0;
    const made = (line as RegExpMatchArray)[1].replace(/%(\.\d+)?[df]/g, () => values[k++]);
    expect(made).toBe("Speed: 5.0 s, 47.0 frames a second (worst frame 51.5 ms; 14 of 236 over 33 ms, 0 of those beside the step player's look); game 12.0 ms, draw 21.3 ms, graphics chip 16.9 ms");
    const frames = reader.match(/^FRAMES = re\.compile\(r'(.*)'\)$/m);
    expect(frames).not.toBeNull();
    expect(new RegExp((frames as RegExpMatchArray)[1]).exec(made)?.slice(1)).toEqual(['5.0', '47.0', '51.5', '12.0', '21.3', '16.9']);
    // (a step's line, as the step player writes it when the step is done)
    expect(stepper).toContain('TEXT("Steps: %d (line %d) %s %s: %s%s"), Logged, Step.Line, *Step.Verb, *Step.Target, *Verdict,');
    const step = reader.match(/^STEP = re\.compile\(r'(.*)'\)$/m);
    expect(step).not.toBeNull();
    expect(new RegExp((step as RegExpMatchArray)[1]).exec('Steps: 3 (line 21) look-at London far: DID')?.slice(1)).toEqual(['3', 'look-at', 'London far']);
    expect(new RegExp((step as RegExpMatchArray)[1]).exec('Steps: 10 (line 30) end-month watched: DID')?.slice(1)).toEqual(['10', 'end-month', 'watched']);
    expect(new RegExp((step as RegExpMatchArray)[1]).exec('Steps: 12 (line 32) close : DID')?.slice(1)).toEqual(['12', 'close', '']);
  });

  it('flies it in one launch, by its name only, and only in a game that has the switch, the step and the war', () => {
    expect(night).toMatch(/^#   speed-keepships    12 min BY NAME ONLY \(25 Dec\)/m);
    const dflt = night.split('\n').find((l) => l.startsWith('[ $# -gt 0 ] || set -- ')) ?? '';
    expect(dflt.length).toBeGreaterThan(100);
    expect(dflt).not.toContain('keepships');
    const fn = night.slice(night.indexOf('keepships() {'), night.indexOf('\n# what the map\'s army and fleet pieces cost'));
    expect(fn.length).toBeGreaterThan(600);
    expect(fn.match(/\bfly /g)).toHaveLength(1);
    expect(fn).toContain('fly "$D/tool/timed.sh" "$n" 900 take "-TheaterSteps=$O/months/keep-ships.steps.txt" -TheaterScreenSize=medium -TheaterR2RowsAsShipped -TheaterWorld -TheaterFar "-TheaterSet=tc.Speed.KeepShips=0,tc.Speed.PiecesSpread=0,tc.Speed.SteadyGlide=0${KSMORE:+,$KSMORE}"');
    // (the war is unpacked from the game's tree and taken away again; a launch that told nothing is not marked as flown)
    expect(fn).toContain('gunzip -c "$T/pacific_run/saves/$w.json.gz" > "$O/months/$w.json" || return 1');
    expect(fn).toContain('gunzip -c "$MONTHS/$v.json.gz" > "$O/months/$v.json" || return 1');
    expect(fn).toContain('w=usa-1942-03-landings-on v=sui-1944-03-late-war');
    expect(fn).toContain('rm -f "$O/months/$w.json" "$O/months/$v.json"');
    expect(fn).toContain('python3 -I "$b" --switch=tc.Speed.KeepShips "$O/months/$n.log"');
    expect(fn).toMatch(/NO READING"\*\) echo "[^"]*not marked[^"]*"; c=1;; esac/);
    const piece = night.slice(night.indexOf('  speed-keepships) if'), night.indexOf('  speed-deckplanes) if'));
    expect(piece).toContain('if ! has "tc.Speed.KeepShips" Campaign/TheaterSpeed.cpp; then out "$n"');
    expect(piece).toContain('elif ! has "SetByStep" Campaign/CampaignStepPlayer.cpp || ! has \'"watched"\' Campaign/CampaignStepPlayer.cpp; then out "$n"');
    expect(piece).toContain('elif [ ! -e "$T/pacific_run/saves/usa-1942-03-landings-on.json.gz" ]; then out "$n"');
    expect(piece).toContain('elif [ ! -e "$MONTHS/sui-1944-03-late-war.json.gz" ]; then out "$n"');
    expect(piece).toContain('else once "$NOW$n" keepships "$n"; fi;;');
  });

  it('sets the view held still and each month beside its twins, and says what the switch spares', () => {
    const out = told();
    expect(out).toContain("== THE CAMPAIGN MAP'S ARMIES AND FLEETS AT A MONTH'S END AND IN A VIEW HELD STILL, WITHOUT AND WITH tc.Speed.KeepShips, ms (block 1 at 0, block 2 at 1, block 3 at 1, block 4 at 0)");
    expect(out).toContain("      the view held still (look-at London far): 5 five seconds' lines wholly inside it, the draw thread 21.4 ms a frame at the median (21.4 to 21.4), the game thread 12.0, the graphics chip 16.9, 46.3 frames a second");
    expect(out).toContain('== the view held still (look-at London far), the draw thread, ms a frame: 21.4 and 21.7 at 0, 19.2 and 19.3 with the switch: SPARES 2.3 ms');
    expect(out).toContain('      in it the game thread, ms a frame: 12.0 at 0, 12.0 with the switch: NOT TO BE TOLD (no difference, the twins overlap)');
    expect(out).toContain("      (5 five seconds' lines at 0, 5 with the switch; a line is taken only where all of it lies between the first and the last look of the stretch)");
    // (the frame that lays a month: ShowFleets and the longest single piece made in it)
    expect(out).toContain('== month 1, the frame that lays it (with FinishMonth), game thread: 758 and 764 ms at 0, 719 and 721 with the switch: SPARES 41 ms');
    expect(out).toContain('      ShowArmies in it 334 at 0, 334 with the switch; made in it at 0: 180 pieces in 306 ms, the longest single one 9.8; with the switch: 180 pieces in 265 ms, the longest single one 4.1');
    expect(out).toContain('      ShowFleets in it 62.0 ms at 0, 21.0 with the switch: SPARES 41.0 ms');
    expect(out).toContain("      its tour's stop 1, the frame that lays it: 343 and 346 ms at 0, 326 and 327 with the switch: SPARES 18 ms");
    expect(out).toContain("== SO, the 2 months' laying frames together: 1516 and 1528 ms of the game thread at 0, 1438 and 1442 with the switch: SPARES 82 ms");
    // (the pieces' own lines are not said of a switch that owes no piece)
    expect(out).not.toContain('KeepPieces');
    expect(out).not.toContain('ShowFleets is no timed job');
    expect(out).not.toContain('NO READING');
    // (the war between two blocks is no block's opening, and nothing was hidden in this flight)
    expect(out).not.toContain('2900');
    expect(out).not.toContain("the pieces' models");
  });

  it('claims nothing where the switch changes nothing, or where the view was not held', () => {
    const same = told({ same: true });
    expect(same).toContain('== the view held still (look-at London far), the draw thread, ms a frame: 21.4 and 21.7 at 0, 21.5 and 21.6 with the switch: NOT TO BE TOLD (no difference, the twins overlap)');
    expect(same).toContain('      ShowFleets in it 62.0 ms at 0, 62.0 with the switch: NOT TO BE TOLD (no difference, the twins overlap)');
    expect(same).not.toContain('SPARES');
    // (looks too short for a whole five seconds between the first and the last: no line is taken, and nothing is said of the view)
    const brief = told({ looks: 2 });
    expect(brief).toContain("== no view held still in this log (no five seconds' line lies wholly between the first and the last of several looks at one place): nothing told of the draw thread");
    expect(brief).not.toContain('== the view held still');
    expect(brief).toContain('      ShowFleets in it 62.0 ms at 0, 21.0 with the switch: SPARES 41.0 ms');
    // (a five seconds' line that began before the first look was done is the eye's travel there, and is left out)
    expect(told({ looks: 4 })).toContain("      the view held still (look-at London far): 1 five seconds' lines wholly inside it");
    // (a look at another place begins a stretch of its own)
    const other = told({ other: true });
    expect(other).toContain("      (5 five seconds' lines at 0, 4 and 5 with the switch; a line is taken only where all of it lies between the first and the last look of the stretch)");
    expect(other).not.toContain('30.0');
  });

  it('says NO READING where the switch was never set, and reads only the switch it is asked for', () => {
    expect(told({ set: false })).toMatch(/WITHOUT AND WITH tc\.Speed\.KeepShips: NO READING: the log has no step that set the switch/);
    // (asked for the pieces' own switch, this log has no step that set it)
    expect(told({}, [])).toMatch(/\(tc\.Speed\.PiecesSpread\): NO READING: the log has no step that set the switch/);
    const bad = spawnSync('python3', ['-I', `${tools}/piecesspread.py`, '--switch=r.ScreenPercentage', '/dev/null'], { encoding: 'utf8' });
    expect(bad.status).toBe(2);
  });
});
