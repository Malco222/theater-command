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
 * Speed, 25 December 2026: the Mac flight that prices the map graphics thread's tc.Speed.PiecesSpread (the campaign map's
 * armies and fleets made only where they are seen; its own proof is tests/speed-pieces-spread.test.ts on that thread's
 * branch). The switch itself is not in this tree until the branches are joined: what stands here is the flight.
 *
 * One launch plays the same two months of one war four times, the switch 0, 3, 3, 0. For that the step player has a
 * new step, "set	tc.NAME=VALUE" (TheaterSpeed::SetByStep), and the speed log a new line after a long frame, the jobs
 * that ran more than once in it with their count and their longest single run: a month's end makes some 180 pieces in
 * one frame, and the long frame's own line gives their sum alone.
 *
 * Nothing here runs Unreal: the game's lines are read from its source, and the reader is tried on made-up logs written
 * in the game's own words.
 */

const root = 'unreal/TheaterCommand';
const tools = `${root}/Tools/speed_night`;
const read = (file: string): string => readFileSync(`${root}/Source/TheaterCommand/${file}`, 'utf8');
const speed: string = read('Campaign/TheaterSpeed.cpp');
const header: string = read('Campaign/TheaterSpeed.h');
const stepper: string = read('Campaign/CampaignStepPlayer.cpp');
const night: string = readFileSync(`${tools}/night-speed.sh`, 'utf8');
const reader: string = readFileSync(`${tools}/piecesspread.py`, 'utf8');
const steps: string[] = readFileSync(`${tools}/month_wait/pieces-spread.steps.txt`, 'utf8').split('\n').filter((l: string) => l && !l.startsWith('#'));

type How = { set?: boolean; fleet?: boolean; blocks?: number; named?: boolean; other?: boolean; values?: string[]; owed?: boolean };

/** A made-up launch of the step file in the game's own words: the same two months in every block. */
function flown(how: How = {}): string {
  const out: string[] = [];
  let at = Date.UTC(2026, 11, 28, 4, 10, 0);
  const stamp = (): string => `[${new Date(at).toISOString().replace(/-/g, '.').replace('T', '-').replace(/:/g, '.').replace(/\.(\d{3})Z$/, ':$1')}][ 12]`;
  const say = (text: string, ms = 16): void => { at += ms; out.push(`${stamp()}LogTheater: Display: ${text}`); };
  const long = (game: number, jobs: Record<string, number>, runs?: [number, number]): void => {
    const named = Object.entries(jobs).filter(([name]) => (how.named ?? true) || name !== 'BuildPiece').sort((a, b) => b[1] - a[1]);
    say(`Speed: a long frame, ${Math.min(Math.round(game), 400)} ms (game ${game.toFixed(1)}, draw 16.0, graphics chip 15.0 ms); its jobs in ms (inner jobs counted in their outer ones too): ${named.map(([n, v]) => `${n} ${v.toFixed(1)}`).join(', ')}`, game);
    if (runs && (how.named ?? true)) say(`Speed: jobs of that frame run more than once: BuildPiece ${runs[0]} times (the longest ${runs[1].toFixed(1)} ms)`, 0);
  };
  let way = 0, loads = 0, month = 0, sets = 0;
  out.push('LogInit: Command Line: -TheaterWorld -TheaterFar -TheaterSet=tc.Speed.PiecesSpread=0,tc.Speed.SteadyGlide=0');
  say('Speed: tc.Speed.PiecesSpread set to 0 (-TheaterSet)');
  say(`Steps: ${steps.length} steps to play from /somewhere/pieces-spread.steps.txt`);
  for (let k = 0; k < steps.length; k += 1) {
    const [verb, target = ''] = steps[k].split('\t');
    if (verb === 'set') {
      if (!(how.set ?? true)) { say(`Steps: ${k + 1} (line ${13 + k}) set ${target}: MISSING`, 1200); continue; }
      const was = way;
      way = Number((how.values ?? [])[sets] ?? target.split('=')[1]);
      sets += 1;
      say(`Speed: tc.Speed.PiecesSpread set to ${way}, was ${was} (a step of the step player)`, 1000);
      // (turned back to 0, the game makes every piece that still owes its model in the next frame)
      if (how.owed && was > 0 && way <= 0) long(196, { KeepPieces: 181, BuildPiece: 180.2, PlayerTick: 190 }, [106, 9.8]);
    } else if (verb === 'load') {
      loads += 1;
      month = 0;
      if (loads > (how.blocks ?? 4)) break;
      const first = loads === 1 ? 2100 : 900, made = way > 0 ? 40 : 310;
      long(first + made * 1.7, { LayOutWar: first + made * 1.7, ShowArmies: 40 + made * 1.7, BuildPiece: made * 1.7 }, [made, 11.8]);
    } else if (verb === 'end-month') {
      if (month % 2 === 0) {
        const m = month / 2;
        say(`Speed: the rules took ${15800 + 300 * m} ms over endMonth`, 16000);
        // (a war that did not play the same months again: the last block's first month has a stop more)
        const stops: [string, number][] = m === 0 ? (how.other && loads === 4 ? [['USSR', 82], ['UK', 61], ['USA', 40]] : [['USSR', 82], ['UK', 61]]) : [['USSR', 74]];
        stops.forEach(([nation, changed], j) => {
          const made = way > 0 ? Math.max(3, Math.floor(changed / 6)) : changed;
          say(`Tour near him: stop ${j + 1} of ${stops.length} (${nation}), the war as it stood then laid and the eye sent on, calmly`, 2200);
          const game = 240 + made * 1.7 + loads;
          long(game, { ShowWar: game - 30, ShowArmies: 60 + made * 1.7, BuildPiece: made * 1.7, SetHolders: 100 }, made * 1.7 >= 20 ? [made, 6.1] : undefined);
          say(`Calm travel: a frame of ${Math.round(game)} ms fell in the eye's travel, and the eye went 100 hundredths of the way it had left in one step (tc.Speed.SteadyGlide 0)`);
          if (way > 0 && how.fleet && j === 0) { at += 200; long(48, { KeepPieces: 41, BuildPiece: 40.6, PlayerTick: 44 }); }
        });
        const made = way > 0 ? 37 : 180;
        say(`Tour near him: over after ${stops.length} of ${stops.length} stops, the month's last picture laid and the eye sent home, calmly`, 2400);
        const game = 450 + made * 1.7 + 2 * loads;
        long(game, { ShowWar: game - 130, PlayerTick: 300, ShowArmies: 28 + made * 1.7, FinishMonth: 290, BuildPiece: made * 1.7, ShowWarRest: 185, SetHolders: 107 }, [made, 9.8]);
        say(`Calm travel: a frame of ${Math.round(game)} ms fell in the eye's travel, and the eye went 100 hundredths of the way it had left in one step (tc.Speed.SteadyGlide 0)`);
        if (way > 0) { at += 300; long(36, { KeepPieces: 6.2, BuildPiece: 6.0, PlayerTick: 30 }); }
        say(`Speed: ms a frame (jobs inside others are counted in both): PlayerTick 3.10 (worst 300.0), ShowArmies 1.20 (worst ${(28 + made * 1.7).toFixed(1)}), BuildPiece 1.00 (worst ${(made * 1.7).toFixed(1)})${way > 0 ? `, KeepPieces 0.90 (worst ${how.fleet ? '41.0' : '6.2'})` : ''}`, 3000);
      }
      month += 1;
    }
    say(`Steps: ${k + 1} (line ${13 + k}) ${verb} ${target}: DID`, 1500);
  }
  return `${out.join('\n')}\n`;
}

function told(how: How = {}): string {
  const dir = mkdtempSync(join(tmpdir(), 'pieces-'));
  writeFileSync(join(dir, 'speed-piecesspread.log'), flown(how));
  const ran = spawnSync('python3', ['-I', `${tools}/piecesspread.py`, join(dir, 'speed-piecesspread.log')], { encoding: 'utf8' });
  expect(ran.status, ran.stderr).toBe(0);
  return ran.stdout;
}

/** A C++ format string with its %-words filled in, to try against the reader's pattern for that line. */
const filled = (format: string, values: string[]): string => {
  let k = 0;
  return format.replace(/%(\.\d+)?[sdfg]/g, () => values[k++] ?? '?');
};
/** A pattern of the reader's, by its name there. */
const pattern = (name: string): RegExp => {
  const m = reader.match(new RegExp(`^${name} = re\\.compile\\(r(['"])(.*)\\1\\)$`, 'm'));
  expect(m, name).not.toBeNull();
  return new RegExp((m as RegExpMatchArray)[2].replace(/\\'/g, "'"));
};

describe("the map's armies and fleets made only where they are seen: the Mac flight (speed-piecesspread)", () => {
  it('sets one of the game\'s own switches between two steps, and nothing of the engine\'s', () => {
    expect(header).toContain('bool SetByStep(const FString& NameIsValue, FString& OutSays);');
    const fn = speed.slice(speed.indexOf('bool SetByStep(const FString& NameIsValue, FString& OutSays)'), speed.indexOf('void NoteRulesCall('));
    expect(fn.length).toBeGreaterThan(400);
    // (only names that begin with "tc.")
    expect(fn).toContain('IConsoleVariable* Variable = Name.StartsWith(TEXT("tc.")) ? IConsoleManager::Get().FindConsoleVariable(*Name) : nullptr;');
    expect(fn).toMatch(/if \(!Variable\)\s*\{[^}]*return false;/);
    expect(fn).toContain('Variable->Set(*Value, ECVF_SetByConsole);');
    // (the step: a switch set is the step's doing; a name the game does not have is a missing step)
    const verb = stepper.slice(stepper.indexOf('else if (Verb == TEXT("set"))'), stepper.indexOf('else if (Verb == TEXT("air-key")'));
    expect(verb).toContain('bOptionDid = TheaterSpeed::SetByStep(Step.Target, Note);');
    expect(verb).toContain('bMissing = !bOptionDid;');
    // (the line the reader cuts the log at is the line the game writes)
    const line = fn.match(/UE_LOG\(LogTheater, Display, TEXT\("(Speed: %s set to %s, was %s \(a step of the step player\))"\)/);
    expect(line).not.toBeNull();
    const made = filled((line as RegExpMatchArray)[1], ['tc.Speed.PiecesSpread', '3', '0']);
    expect(made).toBe('Speed: tc.Speed.PiecesSpread set to 3, was 0 (a step of the step player)');
    expect(pattern('SET').exec(made)?.slice(1, 3)).toEqual(['3', '0']);
    // (and the launch's own word is not taken for a step)
    expect(pattern('SET').test('Speed: tc.Speed.PiecesSpread set to 0 (-TheaterSet)')).toBe(false);
    expect(pattern('LAUNCH').exec('Speed: tc.Speed.PiecesSpread set to 0 (-TheaterSet)')?.[1]).toBe('0');
  });

  it('counts how often a job ran in a long frame and its longest single run, in a line of its own', () => {
    expect(speed).toContain('int32 FrameCalls = 0;');
    expect(speed).toContain('uint64 FrameLongest = 0;');
    const add = speed.slice(speed.indexOf('void AddTime(int32 Slot, uint64 Cycles)'), speed.indexOf('bool SetByStep('));
    expect(add).toContain('++Each[Slot].FrameCalls;');
    expect(add).toContain('Each[Slot].FrameLongest = FMath::Max(Each[Slot].FrameLongest, Cycles);');
    // (both begin again with every frame)
    expect(speed).toMatch(/Slot\.Frame = 0;\s*Slot\.FrameCalls = 0;\s*Slot\.FrameLongest = 0;/);
    // (the line stands after the long frame's own and the lines of what was made, so that those read as they did; only a
    // job that ran more than once and took 20 ms of the frame together is named, so that a battle's log does not double)
    const long = speed.indexOf('TEXT("Speed: a long frame, %.0f ms (game %.1f, draw %.1f, graphics chip %.1f ms)%s; its jobs in ms');
    const kinds = speed.indexOf('TEXT("Speed: still models of that frame by kind, the most points first: %s")');
    const often = speed.indexOf('TEXT("Speed: jobs of that frame run more than once: %s")');
    const shaders = speed.indexOf('TEXT("Speed: shader jobs under way');
    expect(long).toBeGreaterThan(0);
    expect(kinds).toBeGreaterThan(long);
    expect(often).toBeGreaterThan(kinds);
    expect(shaders).toBeGreaterThan(often);
    const block = speed.slice(kinds, often);
    expect(block).toContain('if (Slot->FrameCalls > 1 && Ms(Slot->Frame) >= 20.0)');
    const each = block.match(/FString::Printf\(TEXT\("(%s%s %d times \(the longest %\.1f ms\))"\)/);
    expect(each).not.toBeNull();
    const made = `Speed: jobs of that frame run more than once: ${filled((each as RegExpMatchArray)[1], ['', 'BuildPiece', '182', '4.1'])}${filled((each as RegExpMatchArray)[1], [', ', 'DrawArmour', '31', '2.0'])}`;
    expect(made).toBe('Speed: jobs of that frame run more than once: BuildPiece 182 times (the longest 4.1 ms), DrawArmour 31 times (the longest 2.0 ms)');
    const runs = [...(pattern('OFTEN').exec(made) as RegExpExecArray)[1].matchAll(new RegExp(pattern('RUNS').source, 'g'))].map((m) => m.slice(1, 4));
    expect(runs).toEqual([['BuildPiece', '182', '4.1'], ['DrawArmour', '31', '2.0']]);
  });

  it('plays the same two months four times in one sitting, the switch 0, 3, 3, 0, set before each war is opened', () => {
    const verbs = steps.map((l) => l.split('\t')[0]);
    const known = new Set([...stepper.matchAll(/Verb == TEXT\("([a-z-]+)"\)/g)].map((m) => m[1]));
    for (const v of verbs) expect(known.has(v), v).toBe(true);
    expect(verbs[0]).toBe('load');
    expect(steps.filter((l) => l.startsWith('load\t'))).toEqual(Array(4).fill('load\tger-1943-09-late-war.json\tdoes'));
    expect(steps.filter((l) => l.startsWith('set\t'))).toEqual(['set\ttc.Speed.PiecesSpread=3', 'set\ttc.Speed.PiecesSpread=3', 'set\ttc.Speed.PiecesSpread=0']);
    // (the switch also acts as a war opens: it is set first, and the war opened next)
    steps.forEach((l, k) => { if (l.startsWith('set\t')) expect(steps[k + 1]).toBe('load\tger-1943-09-late-war.json\tdoes'); });
    // (each block: the war, then two months with their tours left to play)
    const block = ['load\tger-1943-09-late-war.json\tdoes', 'end-month\twatched', 'end-month\twatched', 'close', 'end-month\twatched', 'end-month\twatched', 'close'];
    const blocks = steps.join('\n').split(/\nset\t[^\n]*\n/).map((b) => b.split('\n'));
    expect(blocks).toHaveLength(4);
    for (const b of blocks) expect(b).toEqual(block);
    expect(existsSync(`${tools}/month_wait/ger-1943-09-late-war.json.gz`)).toBe(true);
    // (a watched month is the step player's own word)
    expect(stepper).toContain('bMonthWatched = Step.Target.Equals(TEXT("watched"), ESearchCase::IgnoreCase);');
  });

  it('flies it in one launch, by its name only, and only in a game that has the switch and the step', () => {
    expect(night).toMatch(/^#   speed-piecesspread 12 min BY NAME ONLY \(25 Dec\)/m);
    const dflt = night.split('\n').find((l) => l.startsWith('[ $# -gt 0 ] || set -- ')) ?? '';
    expect(dflt.length).toBeGreaterThan(100);
    expect(dflt).not.toContain('piecesspread');
    const fn = night.slice(night.indexOf('piecesspread() {'), night.indexOf("\n# the same for the fleets' ships kept where they stand"));
    expect(fn.length).toBeGreaterThan(600);
    expect(fn.match(/\bfly /g)).toHaveLength(1);
    expect(fn).toContain('fly "$D/tool/timed.sh" "$n" 900 take "-TheaterSteps=$O/months/pieces-spread.steps.txt" -TheaterScreenSize=medium -TheaterR2RowsAsShipped -TheaterWorld -TheaterFar "-TheaterSet=tc.Speed.PiecesSpread=0,tc.Speed.SteadyGlide=0${PSMORE:+,$PSMORE}"');
    // (the unpacked war does not stay on the Mac's disk; a launch that told nothing is not marked as flown)
    expect(fn).toContain('gunzip -c "$MONTHS/ger-1943-09-late-war.json.gz" > "$O/months/ger-1943-09-late-war.json" || return 1');
    expect(fn).toContain('rm -f "$O/months/ger-1943-09-late-war.json"');
    expect(fn).toContain('case "$r" in *"NO READING"*)');
    expect(fn).toMatch(/NO READING"\*\) echo "[^"]*not marked[^"]*"; c=1;; esac/);
    const piece = night.slice(night.indexOf('  speed-piecesspread) if'), night.indexOf('  speed-quickstart) if'));
    expect(piece).toContain('if ! has "tc.Speed.PiecesSpread" Campaign/TheaterSpeed.cpp; then out "$n"');
    expect(piece).toContain('elif ! has "SetByStep" Campaign/CampaignStepPlayer.cpp || ! has \'"watched"\' Campaign/CampaignStepPlayer.cpp; then out "$n"');
    expect(piece).toContain('else once "$NOW$n" piecesspread "$n"; fi;;');
    // (what the gate greps for is in this tree's step player; the switch's own name comes with the map thread's commit)
    expect(stepper).toContain('SetByStep');
    expect(stepper).toContain('"watched"');
  });

  it('sets each frame beside its twins and says what the switch spares', () => {
    const out = told();
    expect(out).toContain("== THE CAMPAIGN MAP'S ARMIES AND FLEETS AT A MONTH'S END, ALL MADE AT ONCE OR ONLY THOSE IN SIGHT (tc.Speed.PiecesSpread), ms (block 1 at 0, block 2 at 3, block 3 at 3, block 4 at 0)");
    expect(out).toContain('   block 1, the switch at 0 (as launched): 2 months ended');
    expect(out).toContain('   block 2, the switch at 3 (set by a step): 2 months ended');
    expect(out).toContain('      month 1, 2 stops of the tour near him (1 of 2 (USSR), 2 of 2 (UK))');
    expect(out).toContain('      month 2, 1 stop of the tour near him (1 of 1 (USSR))');
    // (the frame that lays a month: the game thread, ShowArmies, and the pieces made in it with the longest single one)
    expect(out).toContain('         the frame that lays the month: game thread 758 ms, ShowWar 628, ShowArmies 334, FinishMonth 290, BuildPiece 306 ms in 180 pieces, the longest single one 9.8');
    expect(out).toContain('== month 1, the frame that lays it (with FinishMonth), game thread: 758 and 764 ms at 0, 517 and 519 with the switch: SPARES 243 ms');
    expect(out).toContain('      ShowArmies in it 334 at 0, 91 with the switch; made in it at 0: 180 pieces in 306 ms, the longest single one 9.8; with the switch: 37 pieces in 63 ms, the longest single one 9.8');
    expect(out).toContain("      (ShowFleets is no timed job of this game: the fleets' pieces are in BuildPiece, their laying in ShowWar's other jobs)");
    // (each stop of the tour, twin by twin)
    expect(out).toContain("      its tour's stop 1, the frame that lays it: 380 and 383 ms at 0, 264 and 265 with the switch: SPARES 117 ms");
    expect(out).toContain("      its tour's stop 2, the frame that lays it: 345 and 348 ms at 0, 259 and 260 with the switch: SPARES 87 ms");
    // (a stop whose pieces took under 20 ms together has no count in the log, and the reader says so)
    expect(out).toContain('BuildPiece 17.0 ms (one piece, or under 20 ms together: the log does not count them)');
    // (the war opened again: the launch's first is dearer whatever the switch says and is left out)
    expect(out).toContain("== the frame that opens the war again (a second war of the sitting; the launch's first, 2627 ms, is left out): 1427 ms at 0, 968 with the switch: SPARES 459 ms with a single twin on one side: a hint");
    expect(out).toContain("== frames over a tenth of a second in the eye's calm travel: at 0 10, median 382 ms, longest 764; with the switch 10, median 264 ms, longest 519");
    expect(out).toContain('== KeepPieces with the switch (the pieces made after, and those that come into sight): at most 6.2 ms in any one frame; 4 long frames had 5 ms of it or more, the most 6.2 ms in a frame of 36 on the game thread\n');
    expect(out).toContain("== SO, the 2 months' laying frames together: 1516 and 1528 ms of the game thread at 0, 1034 and 1038 with the switch: SPARES 486 ms");
    expect(out).not.toContain('NO READING');
    expect(out).not.toContain('THE MONTHS DIFFER');
    expect(out).not.toContain('A FRAME OVER 33 MS');
  });

  it('names what could speak against the switch, and what makes twins no twins', () => {
    // (a great fleet made whole in one frame after a stop)
    const fleet = told({ fleet: true });
    expect(fleet).toContain('== KeepPieces with the switch (the pieces made after, and those that come into sight): at most 41.0 ms in any one frame; 8 long frames had 5 ms of it or more, the most 41.0 ms in a frame of 48 on the game thread: A FRAME OVER 33 MS THAT THE SWITCH MADE, to be weighed against what it spares');
    expect(fleet).toContain('SPARES 243 ms');
    // (the war did not play the same months again)
    const other = told({ other: true });
    expect(other).toContain('   THE MONTHS DIFFER FROM BLOCK TO BLOCK (stops of the tour, month by month: block 1 2 1; block 2 2 1; block 3 2 1; block 4 3 1)');
    expect(other).toContain('(another count of laid stops from block to block: 2 and 3 at 0, 2 with the switch; only those every block has are set side by side)');
    // (the flight turns the switch back to 0 between two wars, and the game then pays every piece still owed in one
    // frame: that frame is the flight's own doing, said apart and counted neither against the switch nor as a frame at 0)
    const owed = told({ owed: true });
    expect(owed).toContain("      as the switch was turned back to 0 the pieces still owed were made at once: KeepPieces 181 ms in a frame of 196 on the game thread (the flight's own doing between two wars, no frame of play: in no figure but this block's five seconds' lines)");
    expect(owed).toContain('== KeepPieces with the switch (the pieces made after, and those that come into sight): at most 6.2 ms in any one frame; 4 long frames had 5 ms of it or more, the most 6.2 ms in a frame of 36 on the game thread\n');
    expect(owed).toContain("== SO, the 2 months' laying frames together: 1516 and 1528 ms of the game thread at 0, 1034 and 1038 with the switch: SPARES 486 ms");
    expect(owed).not.toContain('A FRAME OVER 33 MS');
    expect(told()).not.toContain('turned back to 0');
    // (the launch ended in its last block: that block is left out and said, the rest still told as a hint)
    const short = told({ blocks: 3 });
    expect(short).toContain('   BLOCK 4 HAS NO MONTH LAID (the launch ran out of time?): left out, so a way has fewer twins');
    expect(short).toContain('== month 1, the frame that lays it (with FinishMonth), game thread: 758 ms at 0, 517 and 519 with the switch: SPARES 240 ms with a single twin on one side: a hint');
    expect(short).toContain('and no second war at 0 in this log to set beside it');
    expect(short).not.toContain('NO READING');
  });

  it('says NO READING where nothing was priced', () => {
    expect(told({ set: false })).toMatch(/: NO READING: the log has no step that set the switch/);
    expect(told({ values: ['0', '0', '0'] })).toMatch(/: NO READING: THE SWITCH DID NOT HOLD both ways \(block 1 at 0, block 2 at 0, block 3 at 0, block 4 at 0\)/);
    expect(told({ named: false })).toMatch(/: NO READING: no long frame of this log names BuildPiece/);
    // (the launch ended before a month was laid with the switch)
    expect(told({ blocks: 1 })).toMatch(/: NO READING: no month was laid in block 2 /);
  });
});
