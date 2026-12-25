// The game started sooner (the whole-game thread's tc.Speed.GroundAhead and tc.Speed.AssetsAhead, 25 December 2026): the
// campaign map's ground, and the engine's search through its asset files, are begun as the game's module starts. Both
// are read once, there, so the Mac prices them by launches, and a launch's whole time cannot show them: in the MacBook
// Air's 93 launches of the night of 24 December the engine's own total ran from 11 to 27 s, nearly all of the swing
// before the game's module is even loaded. What comes after the module's first line is steady but for the engine's last
// step, which stood for the asset search about 0.55 or about 2.1 s, as by the toss of a coin. night-speed.sh's piece
// speed-groundahead launches the same short sitting as built, with each switch and with both, then the same backwards,
// and startspan.py reads each switch by itself: the ground by the module's first line to "Campaign table built", the
// assets by the engine's last step.
// Held here: the piece flies by name only, on the whole world, in a game that has either switch, and stops a launch
// with AssetsAhead that does not come up within a minute, flying no further one with it; the reader tells a gain put
// into made-up logs by the stretch that is the switch's own, not by a total that swings; it judges no toss of a coin
// from one launch; and it says so when a switch did not act, when the ground's head start was thrown away, when the
// engine searched again or inside the call, when the game never came up, or when the maps differ.
// @ts-ignore (node's own modules: the test reads the night's script from the tree and runs the reader)
import { spawnSync } from 'node:child_process';
// @ts-ignore
import { mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

const tools = 'unreal/TheaterCommand/Tools/speed_night';
const night: string = readFileSync(`${tools}/night-speed.sh`, 'utf8');
const steps: string = readFileSync(`${tools}/ground_ahead/ground-ahead.steps.txt`, 'utf8');

type How = {
  before: number; toData?: number; table: number; rest?: number; search?: number; regions?: number; heat?: number;
  ahead?: boolean; waited?: number; thrown?: boolean;
  assets?: boolean; call?: number; left?: number; again?: boolean; said?: 'nolist'; never?: boolean;
};

/** A made-up launch's log, in the words the Mac's logs of 24 December have and GroundAhead.cpp and LaunchAhead.cpp write. */
function launch(how: How): string {
  const lines: string[] = ['Log file open, 12/28/26 03:00:00'];
  const t0 = Date.UTC(2026, 11, 28, 3, 0, 0);
  let at = t0;
  const line = (text: string, when = at) => {
    const d = new Date(Math.round(when));
    const two = (n: number) => String(n).padStart(2, '0');
    lines.push(`[${d.getUTCFullYear()}.${two(d.getUTCMonth() + 1)}.${two(d.getUTCDate())}-${two(d.getUTCHours())}.${two(d.getUTCMinutes())}.${two(d.getUTCSeconds())}:${String(d.getUTCMilliseconds()).padStart(3, '0')}][  0]${text}`);
  };
  const go = (s: number) => { at += s * 1000; };
  const search = how.search ?? 0.55;
  line('LogConfig: CVar [[con.DebugLateDefault:1]] deferred - dummy variable created');
  go(how.before);
  line("LogModuleManager: InternalLoadLibrary: 'TheaterCommand' ('/Users/x/libUnrealEditor-TheaterCommand.dylib')");
  line('LogTheater: Display: Release 2 ship list: 321 of 421 features on');
  const begun = at;
  if (how.said === 'nolist') line("LogTheater: Display: Assets ahead: the engine has no list of assets yet as the game's module starts. Its search begins when the engine asks, as before.");
  if (how.assets) {
    go((how.call ?? 2) / 1000);
    line(`LogTheater: Display: Assets ahead: the engine's search of its asset files is begun as the game starts (tc.Speed.AssetsAhead); the call took ${how.call ?? 2} ms`);
    line('LogAssetRegistry: Display: AssetDataGatherer spent 0.000s loading caches from ../x/Intermediate/CachedAssetRegistry.', begun);
  }
  if (how.ahead) line("LogTheater: Display: Ground ahead: the campaign map's ground is begun as the game starts (tc.Speed.GroundAhead).");
  go(how.toData ?? 1.82);
  line(`LogTheater: Campaign data: ${how.regions ?? 2067} regions, 60 nations, 171 corps`);
  if (how.assets) line(`LogAssetRegistry: AssetRegistryGather time ${search.toFixed(4)}s: AssetDataDiscovery 0.0000s. Wall time 9.0s.`, begun + (search + 0.4) * 1000);
  if (how.thrown) line('LogTheater: Display: Ground ahead: what was begun as the game started is not what the table asks for now. It makes its ground itself.');
  go(how.table);
  if (how.ahead && !how.thrown) {
    line(`LogTheater: Display: Ground ahead: done 0.61 s after the game's start for the map's data, 1.40 s Europe's ground, 2.05 s the world's, 0.90 s the patterns; the table stood waiting for them ${(how.waited ?? 0.31).toFixed(2)} s`);
  }
  line(`LogTheater: Campaign table built in ${how.table.toFixed(2)} s: 0 labels, 0 army pieces`);
  go(how.rest ?? 0.65);
  // (the engine's last step: its last library, then the asset search it stands for, then "Engine is initialized")
  line("LogModuleManager: InternalLoadLibrary: 'SequenceRecorderSections' ('/x/libUnrealEditor-SequenceRecorderSections.dylib')");
  if (how.never) return lines.join('\n') + '\n';
  go(0.108);
  if (!how.assets || how.again) {
    line('LogAssetRegistry: Display: AssetDataGatherer spent 0.000s loading caches from ../x/Intermediate/CachedAssetRegistry.');
    go(search);
    line(`LogAssetRegistry: AssetRegistryGather time ${(search - 0.05).toFixed(4)}s: AssetDataDiscovery 0.0000s. Wall time 11.2s.`);
  }
  if (how.assets) {
    go((how.left ?? 0) / 1000);
    line(`LogTheater: Display: Assets ahead: the search was begun ${((at - begun) / 1000).toFixed(2)} s before the engine's last step; ${how.left ?? 0} ms were left to wait for there`);
  }
  go(0.002);
  line('LogInit: Running DelayedAutoRegister Phase EndOfEngineInit');
  go(0.05);
  line('LogInit: Display: Engine is initialized. Leaving FEngineLoop::Init()');
  line(`LogLoad: (Engine Initialization) Total time: ${((at - t0) / 1000 + 0.87).toFixed(2)} seconds`);
  go(9);
  line(`LogTheater: Display: Speed: the machine: heat moderate (${how.heat ?? 1} of 4)`);
  return lines.join('\n') + '\n';
}

function read(flights: Record<string, How | null>, what: Record<string, string>): string {
  const folder = mkdtempSync(join(tmpdir(), 'ahead-'));
  for (const [name, how] of Object.entries(flights)) if (how) writeFileSync(join(folder, `${name}.log`), launch(how));
  const run = spawnSync('python3', ['-I', `${tools}/startspan.py`, folder, ...Object.keys(flights).map((n) => `${n}=${what[n]}`)], { encoding: 'utf8' });
  expect(run.status, run.stderr).toBe(0);
  return run.stdout;
}
const SET = 'tc.Speed.GroundAhead=1';
const ASSETS = 'tc.Speed.AssetsAhead=1';
const SPAN = 'MODULE TO TABLE BUILT (the';
const UPTO = 'MODULE TO THE LAST STEP (all';
const LAST = "THE ENGINE'S LAST STEP (it";
const TAIL = 'MODULE TO ENGINE READY (all';
const TOTAL = "the engine's own total";
/** The verdicts under one switch's heading. */
function under(out: string, name: string): string[] {
  const all = out.split('\n');
  const from = all.indexOf(`== ${name}`);
  expect(from, out).toBeGreaterThan(-1);
  const rest = all.slice(from + 1);
  const end = rest.findIndex((l) => !l.startsWith('   '));
  return end < 0 ? rest : rest.slice(0, end);
}
const lineOf = (lines: string[], has: string) => lines.find((l) => l.includes(has))!;

describe('speed-groundahead: the launch started sooner, priced on the Mac', () => {
  it('flies by name only, each way and back, on the whole world, and only in a game that has a switch', () => {
    const list = night.match(/^\[ \$# -gt 0 \] \|\| set -- (.+)$/m);
    expect(list).not.toBeNull();
    expect(list![1]).not.toContain('speed-groundahead');
    expect(night).toMatch(/^#   speed-groundahead 9 min  BY NAME ONLY/m);
    const body = night.slice(night.indexOf('groundahead() {'), night.indexOf('# a land battle opened and left'));
    // (as built, ground, assets, both, and the same backwards: each switch has two launches with and two without beside
    // each setting of the other, and a Mac that warms through the piece warms both sides alike)
    expect(body).toContain('ways="- G A GA GA A G -"');
    expect(body).toContain('ways="- A - A"');
    expect(body).toContain('ways="- G - G"');
    expect(body).toContain('ways="$ways GR"');
    expect(body).toContain('set="tc.Speed.GroundAhead=1"');
    expect(body).toContain('set="${set:+$set,}tc.Speed.AssetsAhead=1"');
    expect(body).toContain('-TheaterWorld -TheaterFar');
    expect(body).toContain('-TheaterR2RowsAsShipped');
    expect(body).toContain('startspan.py');
    expect(night).toMatch(/speed-groundahead\) if ! has "tc\.Speed\.GroundAhead" Campaign\/GroundAhead\.cpp && ! has "tc\.Speed\.AssetsAhead" LaunchAhead\.cpp; then out /);
    // (the Mac's bash is 3.2: a case inside $( ) does not parse there)
    expect(body).not.toMatch(/\$\([^)]*\bcase\b/);
    // (the sitting: a war begun and two places, as tab-separated steps)
    const played = steps.split('\n').filter((l) => l && !l.startsWith('#'));
    expect(played).toEqual(['start\tGER 1939-09 seed 1\tdoes', 'look-at\tKiev middle', 'look-at\tKansas City middle']);
  });

  it('stops a launch with the asset search ahead that does not come up within a minute, and flies no further one with it', () => {
    const body = night.slice(night.indexOf('groundahead() {'), night.indexOf('# a land battle opened and left'));
    // (the whole-game thread's condition: no "Engine is initialized" 60 s after the log began means stop, the switch stays 0)
    expect(body).toContain('case " ${*:2} " in *tc.Speed.AssetsAhead=1*) initcap "$n" & wp=$!;; esac');
    expect(body).toContain('[ $k -lt ${INITCAP:-60} ]');
    expect(body).toContain('! grep -a -q "Engine is initialized" "$D/logs/$n.log"');
    // (stopped the way run.sh stops a flight as planned: by its .stop file, never by killing a game this script did not start)
    expect(body).toContain('touch "$W/$n.stop"');
    expect(body).not.toMatch(/pkill|killall/);
    expect(body).toContain('kill "$wp" 2>/dev/null; wait "$wp" 2>/dev/null');
    expect(body).toContain('bad=1');
    expect(body).toContain('[ -n "$bad" ] && { echo "    $n-$i: left out: no further launch with tc.Speed.AssetsAhead after the one that did not come up"; continue; }');
    expect(body).toContain('THE SWITCH STAYS 0');
    // (and the reader says of such a log what it is)
    const out = read(
      { 'n-1': { before: 6, table: 6.15 }, 'n-2': { before: 6, table: 6.15, assets: true, never: true }, 'n-3': { before: 6, table: 6.2 } },
      { 'n-1': 'as built', 'n-2': ASSETS, 'n-3': 'as built' },
    );
    expect(out).toContain('n-2 (tc.Speed.AssetsAhead=1): THE ENGINE NEVER SAID IT WAS READY');
    expect(out).not.toContain('A GAIN');
  });

  it('tells a gain by the span from the module to the table, whatever the engine took before it', () => {
    const out = read(
      {
        'a-1': { before: 6.9, table: 6.15, search: 2.07 },
        'a-2': { before: 11.8, toData: 1.94, table: 4.62, ahead: true },
        'a-3': { before: 4.7, table: 6.21 },
        'a-4': { before: 9.3, toData: 1.95, table: 4.6, search: 2.07, ahead: true },
      },
      { 'a-1': 'as built', 'a-2': SET, 'a-3': 'as built', 'a-4': SET },
    );
    const told = under(out, 'tc.Speed.GroundAhead');
    expect(lineOf(told, SPAN)).toContain('without 7.97, 8.03 s; with 6.56, 6.55 s');
    expect(lineOf(told, SPAN)).toMatch(/1\.4\d s LESS with it, A GAIN \(at least 1\.41 s in every pair; launches of one kind lie up to 0\.06 s apart by themselves\)/);
    expect(lineOf(told, UPTO)).toMatch(/1\.4\d s LESS with it, A GAIN/);
    // (the engine's own total is slower with the switch here, by the Mac's own swing before the module: not a verdict;
    // and the whole of module to engine ready has the last step's toss of a coin in it)
    expect(lineOf(told, TOTAL)).toContain('NOT TO BE TOLD');
    expect(lineOf(told, TAIL)).toContain('NOT TO BE TOLD');
    expect(lineOf(told, LAST)).toContain('NOT TO BE TOLD');
    expect(out).toContain('THE TABLE STOOD WAITING 0.31 s');
    expect(out).toContain("the engine before the module, which no switch of the game's can touch: 4.70 to 11.80 s in these 4 launches");
    expect(out).toContain('a-1: the engine\'s own lines: its asset search began in the last step and the step stood 2.07 s for it');
    expect(out).not.toContain('DID NOT ACT');
  });

  it('tells nothing where nothing is, and no total from one launch of a kind', () => {
    const none = read(
      { 'b-1': { before: 6, table: 6.15 }, 'b-2': { before: 6, table: 6.2, ahead: true }, 'b-3': { before: 6, table: 6.25 }, 'b-4': { before: 6, table: 6.1, ahead: true } },
      { 'b-1': 'as built', 'b-2': SET, 'b-3': 'as built', 'b-4': SET },
    );
    expect(lineOf(under(none, 'tc.Speed.GroundAhead'), SPAN)).toContain('NOT TO BE TOLD');
    const one = under(read({ 'c-1': { before: 12, table: 6.15, search: 2.07 }, 'c-2': { before: 5, toData: 1.95, table: 4.6, ahead: true } }, { 'c-1': 'as built', 'c-2': SET }), 'tc.Speed.GroundAhead');
    expect(lineOf(one, SPAN)).toMatch(/A GAIN \(ONE LAUNCH OF A KIND in a pair; at least 1\.4\d s/);
    expect(lineOf(one, TOTAL)).toContain('NOT TO BE TOLD from one launch of a kind');
    // (one launch's toss of the coin is no price: here the launch without had the long search and the one with the short)
    expect(lineOf(one, LAST)).toContain('NOT TO BE TOLD from one launch of a kind');
    expect(lineOf(one, TAIL)).toContain('NOT TO BE TOLD from one launch of a kind');
    // (a loss is told as one)
    const loss = read(
      { 'd-1': { before: 6, table: 6.15 }, 'd-2': { before: 6, toData: 2.9, table: 6.2, ahead: true, waited: 5.9 }, 'd-3': { before: 6, table: 6.2 } },
      { 'd-1': 'as built', 'd-2': SET, 'd-3': 'as built' },
    );
    expect(lineOf(under(loss, 'tc.Speed.GroundAhead'), SPAN)).toMatch(/1\.1\d s MORE with it, A LOSS/);
  });

  it('prices each of two switches by itself, the ground by its span and the asset search by the last step', () => {
    // (as built, ground, assets, both, and back; the search's toss of a coin falls where it will)
    const flights: Record<string, How> = {
      'p-1': { before: 6.9, table: 6.15, search: 2.07 },
      'p-2': { before: 4.7, toData: 1.94, table: 4.62, ahead: true },
      'p-3': { before: 7.3, table: 6.16, search: 2.07, assets: true },
      'p-4': { before: 8.6, toData: 1.94, table: 4.66, assets: true, ahead: true, left: 40 },
      'p-5': { before: 7.4, toData: 1.96, table: 4.63, search: 2.07, assets: true, ahead: true },
      'p-6': { before: 5.2, table: 6.18, assets: true },
      'p-7': { before: 6.0, toData: 1.95, table: 4.69, search: 2.07, ahead: true },
      'p-8': { before: 8.1, table: 6.23 },
    };
    const both = `${SET},${ASSETS}`;
    const out = read(flights, { 'p-1': 'as built', 'p-2': SET, 'p-3': ASSETS, 'p-4': both, 'p-5': both, 'p-6': ASSETS, 'p-7': SET, 'p-8': 'as built' });
    const ground = under(out, 'tc.Speed.GroundAhead');
    // (launches compared only where the other switch was set alike: a slash parts the two sets)
    expect(lineOf(ground, SPAN)).toContain('without 7.97, 8.05 / 7.98, 8.00 s; with 6.56, 6.64 / 6.60, 6.59 s');
    expect(lineOf(ground, SPAN)).toMatch(/1\.4\d s LESS with it, A GAIN \(at least 1\.3\d s in every pair/);
    expect(lineOf(ground, UPTO)).toContain('A GAIN');
    expect(lineOf(ground, LAST)).toContain('NOT TO BE TOLD');
    const assets = under(out, 'tc.Speed.AssetsAhead');
    expect(lineOf(assets, LAST)).toContain('without 2.23, 0.71 / 0.71, 2.23 s; with 0.16, 0.16 / 0.20, 0.16 s');
    // (the least gain is a short search saved, the average holds the long ones too: both are said)
    expect(lineOf(assets, LAST)).toMatch(/1\.3\d s LESS with it, A GAIN \(at least 0\.51 s in every pair; launches of one kind lie up to 1\.52 s apart by themselves\)/);
    expect(lineOf(assets, TAIL)).toContain('A GAIN');
    expect(lineOf(assets, SPAN)).toContain('NOT TO BE TOLD');
    expect(lineOf(assets, UPTO)).toContain('NOT TO BE TOLD');
    expect(lineOf(assets, TOTAL)).toContain('NOT TO BE TOLD');
    expect(out).toContain('p-4: assets ahead said: the call took 2 ms; begun 7.40 s before the engine\'s last step, 40 ms LEFT TO WAIT FOR there');
    expect(out).toMatch(/p-3: the engine's own lines: its asset search began 8\.6\d s BEFORE the last step and was over 6\.1\d s before it \(2\.47 s of search\)/);
    expect(out).not.toContain('DID NOT ACT');
    expect(out).not.toContain('TIMES');
  });

  it('says when the asset search ahead gave nothing: done again by the engine, run inside the call, or never begun', () => {
    // (the engine searches again at its last step: the game's own line still says nothing was left, the last step says otherwise)
    const again = read(
      {
        'q-1': { before: 6, table: 6.15 }, 'q-2': { before: 6, table: 6.15, assets: true, again: true },
        'q-3': { before: 6, table: 6.2, search: 2.07 }, 'q-4': { before: 6, table: 6.2, search: 2.07, assets: true, again: true },
      },
      { 'q-1': 'as built', 'q-2': ASSETS, 'q-3': 'as built', 'q-4': ASSETS },
    );
    expect(again).toContain('q-2: THE ENGINE SEARCHED ITS ASSET FILES 2 TIMES');
    expect(again).toContain('0 ms LEFT TO WAIT FOR there');
    expect(lineOf(under(again, 'tc.Speed.AssetsAhead'), LAST)).toContain('NOT TO BE TOLD');
    expect(again).not.toContain('A GAIN');
    // (the search runs inside the call: the last step is short, and the start is longer by as much before it)
    const inside = read(
      {
        'r-1': { before: 6, table: 6.15, search: 2.07 }, 'r-2': { before: 6, table: 6.15, assets: true, call: 1900 },
        'r-3': { before: 6, table: 6.2, search: 2.07 }, 'r-4': { before: 6, table: 6.2, assets: true, call: 1900 },
      },
      { 'r-1': 'as built', 'r-2': ASSETS, 'r-3': 'as built', 'r-4': ASSETS },
    );
    expect(inside).toContain('r-2: THE SEARCH RAN INSIDE THE CALL (1900 ms)');
    const told = under(inside, 'tc.Speed.AssetsAhead');
    expect(lineOf(told, LAST)).toContain('A GAIN');
    expect(lineOf(told, UPTO)).toMatch(/1\.90 s MORE with it, A LOSS/);
    expect(lineOf(told, TAIL)).toContain('NOT TO BE TOLD');
    // (set, and the game says it could not begin)
    const none = read({ 's-1': { before: 6, table: 6.15 }, 's-2': { before: 6, table: 6.15, said: 'nolist' } }, { 's-1': 'as built', 's-2': ASSETS });
    expect(none).toContain("s-2: THE SWITCH DID NOT ACT: tc.Speed.AssetsAhead set; the engine had no list of assets yet at the module's start");
  });

  it('says when the switch did not act, when its head start was thrown away, and when a launch cannot be read', () => {
    const out = read(
      {
        'e-1': { before: 6, table: 6.15 },
        'e-2': { before: 6, table: 6.15 },                              // set, and the game says nothing of it
        'e-3': { before: 6, table: 6.3, ahead: true, thrown: true },
        'e-4': null,
      },
      { 'e-1': 'as built', 'e-2': SET, 'e-3': SET, 'e-4': SET },
    );
    expect(out).toContain('e-2: THE SWITCH DID NOT ACT');
    expect(out).toContain('e-3: THE HEAD START WAS THROWN AWAY');
    expect(out).toContain('e-4 (tc.Speed.GroundAhead=1): NO LOG');
    const maps = read({ 'f-1': { before: 6, table: 4.5, regions: 915 }, 'f-2': { before: 6, table: 4.7, ahead: true } }, { 'f-1': 'as built', 'f-2': SET });
    expect(maps).toContain('NOT THE SAME MAP in every launch');
    expect(maps).not.toContain('A GAIN');
    const heat = read(
      { 'g-1': { before: 6, table: 6.15 }, 'g-2': { before: 6, toData: 1.95, table: 4.6, ahead: true, heat: 3 }, 'g-3': { before: 6, table: 6.2 } },
      { 'g-1': 'as built', 'g-2': SET, 'g-3': 'as built' },
    );
    expect(heat).toContain('NOT AT THE SAME HEAT');
  });
});
