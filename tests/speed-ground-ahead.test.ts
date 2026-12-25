// The game started sooner (the whole-game thread's tc.Speed.GroundAhead, 25 December 2026): the campaign map's ground is
// begun on threads of its own as the game's module starts. It is read once, there, so the Mac prices it by launches, and
// a launch's whole time cannot show it: in the MacBook Air's 93 launches of the night of 24 December the engine's own
// total ran from 11 to 27 s, nearly all of the swing before the game's module is even loaded. night-speed.sh's piece
// speed-groundahead launches the same short sitting as built and with the switch in turns, and startspan.py reads the
// span the switch can change: the module's first line to "Campaign table built".
// Held here: the piece flies by name only and in turns, on the whole world, in a game that has the switch; the reader
// tells a gain put into made-up logs by the span, not by a total that swings; it judges nothing noisy from one launch
// without; and it says so when the switch did not act, when the head start was thrown away, or when the maps differ.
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

type How = { before: number; toData?: number; table: number; after: number; ahead?: boolean; waited?: number; thrown?: boolean; regions?: number; heat?: number };

/** A made-up launch's log, in the words the Mac's logs of 24 December have and GroundAhead.cpp writes. */
function launch(how: How): string {
  const lines: string[] = ['Log file open, 12/28/26 03:00:00'];
  let at = Date.UTC(2026, 11, 28, 3, 0, 0);
  const line = (text: string) => {
    const d = new Date(Math.round(at));
    const two = (n: number) => String(n).padStart(2, '0');
    lines.push(`[${d.getUTCFullYear()}.${two(d.getUTCMonth() + 1)}.${two(d.getUTCDate())}-${two(d.getUTCHours())}.${two(d.getUTCMinutes())}.${two(d.getUTCSeconds())}:${String(d.getUTCMilliseconds()).padStart(3, '0')}][  0]${text}`);
  };
  const go = (s: number) => { at += s * 1000; };
  line('LogConfig: CVar [[con.DebugLateDefault:1]] deferred - dummy variable created');
  go(how.before);
  line("LogModuleManager: InternalLoadLibrary: 'TheaterCommand' ('/Users/x/libUnrealEditor-TheaterCommand.dylib')");
  line('LogTheater: Display: Release 2 ship list: 321 of 421 features on');
  if (how.ahead) line("LogTheater: Display: Ground ahead: the campaign map's ground is begun as the game starts (tc.Speed.GroundAhead).");
  go(how.toData ?? 1.82);
  line(`LogTheater: Campaign data: ${how.regions ?? 2067} regions, 60 nations, 171 corps`);
  if (how.thrown) line('LogTheater: Display: Ground ahead: what was begun as the game started is not what the table asks for now. It makes its ground itself.');
  go(how.table);
  if (how.ahead && !how.thrown) {
    line(`LogTheater: Display: Ground ahead: done 0.61 s after the game's start for the map's data, 1.40 s Europe's ground, 2.05 s the world's, 0.90 s the patterns; the table stood waiting for them ${(how.waited ?? 0.31).toFixed(2)} s`);
  }
  line(`LogTheater: Campaign table built in ${how.table.toFixed(2)} s: 0 labels, 0 army pieces`);
  go(how.after);
  line('LogInit: Display: Engine is initialized. Leaving FEngineLoop::Init()');
  line(`LogLoad: (Engine Initialization) Total time: ${(how.before + (how.toData ?? 1.82) + how.table + how.after + 0.87).toFixed(2)} seconds`);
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

describe('speed-groundahead: the launch started sooner, priced on the Mac', () => {
  it('flies by name only, in turns, on the whole world, and only in a game that has the switch', () => {
    const list = night.match(/^\[ \$# -gt 0 \] \|\| set -- (.+)$/m);
    expect(list).not.toBeNull();
    expect(list![1]).not.toContain('speed-groundahead');
    expect(night).toMatch(/^#   speed-groundahead 5 min  BY NAME ONLY/m);
    const body = night.slice(night.indexOf('groundahead() {'), night.indexOf('# a land battle opened and left'));
    // (without, with, without, with: the two without say how far launches differ by themselves; never the first launch alone)
    expect(body).toContain('ways="0 1 0 1"');
    expect(body).toContain('"-TheaterSet=tc.Speed.GroundAhead=1"');
    expect(body).toContain('-TheaterWorld -TheaterFar');
    expect(body).toContain('-TheaterR2RowsAsShipped');
    expect(body).toContain('startspan.py');
    expect(night).toMatch(/speed-groundahead\) if ! has "tc\.Speed\.GroundAhead" Campaign\/GroundAhead\.cpp; then out /);
    // (the Mac's bash is 3.2: a case inside $( ) does not parse there)
    expect(body).not.toMatch(/\$\([^)]*\bcase\b/);
    // (the sitting: a war begun and two places, as tab-separated steps)
    const played = steps.split('\n').filter((l) => l && !l.startsWith('#'));
    expect(played).toEqual(['start\tGER 1939-09 seed 1\tdoes', 'look-at\tKiev middle', 'look-at\tKansas City middle']);
  });

  it('tells a gain by the span from the module to the table, whatever the engine took before it', () => {
    const out = read(
      {
        'a-1': { before: 6.9, table: 6.15, after: 2.4 },
        'a-2': { before: 11.8, toData: 1.94, table: 4.62, after: 1.5, ahead: true },
        'a-3': { before: 4.7, table: 6.21, after: 1.6 },
        'a-4': { before: 9.3, toData: 1.95, table: 4.6, after: 3.0, ahead: true },
      },
      { 'a-1': 'as built', 'a-2': SET, 'a-3': 'as built', 'a-4': SET },
    );
    const span = out.split('\n').find((l) => l.includes('MODULE TO TABLE BUILT (all'))!;
    expect(span).toContain('without 7.97, 8.03 s; with 6.56, 6.55 s');
    expect(span).toMatch(/1\.4\d s LESS with it, A GAIN \(the launches without are 0\.06 s apart by themselves\)/);
    // (the engine's own total is slower with the switch here, by the Mac's own swing before the module: not a verdict)
    const total = out.split('\n').find((l) => l.includes("the engine's own total"))!;
    expect(total).toContain('NOT TO BE TOLD');
    expect(out).toContain('THE TABLE STOOD WAITING 0.31 s');
    expect(out).not.toContain('DID NOT ACT');
  });

  it('tells nothing where nothing is, and no total from one launch without', () => {
    const none = read(
      { 'b-1': { before: 6, table: 6.15, after: 2 }, 'b-2': { before: 6, table: 6.2, after: 2, ahead: true }, 'b-3': { before: 6, table: 6.25, after: 2 }, 'b-4': { before: 6, table: 6.1, after: 2, ahead: true } },
      { 'b-1': 'as built', 'b-2': SET, 'b-3': 'as built', 'b-4': SET },
    );
    expect(none.split('\n').find((l) => l.includes('MODULE TO TABLE BUILT (all'))).toContain('NOT TO BE TOLD');
    const one = read({ 'c-1': { before: 12, table: 6.15, after: 2 }, 'c-2': { before: 5, toData: 1.95, table: 4.6, after: 2, ahead: true } }, { 'c-1': 'as built', 'c-2': SET });
    expect(one.split('\n').find((l) => l.includes('MODULE TO TABLE BUILT (all'))).toMatch(/A GAIN \(ONE LAUNCH WITHOUT/);
    expect(one.split('\n').find((l) => l.includes("the engine's own total"))).toContain('NOT TO BE TOLD from one launch without');
    // (a loss is told as one)
    const loss = read(
      { 'd-1': { before: 6, table: 6.15, after: 2 }, 'd-2': { before: 6, toData: 2.9, table: 6.2, after: 2, ahead: true, waited: 5.9 }, 'd-3': { before: 6, table: 6.2, after: 2 } },
      { 'd-1': 'as built', 'd-2': SET, 'd-3': 'as built' },
    );
    expect(loss.split('\n').find((l) => l.includes('MODULE TO TABLE BUILT (all'))).toMatch(/1\.1\d s MORE with it, A LOSS/);
  });

  it('says when the switch did not act, when its head start was thrown away, and when a launch cannot be read', () => {
    const out = read(
      {
        'e-1': { before: 6, table: 6.15, after: 2 },
        'e-2': { before: 6, table: 6.15, after: 2 },                              // set, and the game says nothing of it
        'e-3': { before: 6, table: 6.3, after: 2, ahead: true, thrown: true },
        'e-4': null,
      },
      { 'e-1': 'as built', 'e-2': SET, 'e-3': SET, 'e-4': SET },
    );
    expect(out).toContain('e-2: THE SWITCH DID NOT ACT');
    expect(out).toContain('e-3: THE HEAD START WAS THROWN AWAY');
    expect(out).toContain('e-4 (tc.Speed.GroundAhead=1): NO LOG');
    const maps = read({ 'f-1': { before: 6, table: 4.5, after: 2, regions: 915 }, 'f-2': { before: 6, table: 4.7, after: 2, ahead: true } }, { 'f-1': 'as built', 'f-2': SET });
    expect(maps).toContain('NOT THE SAME MAP in every launch');
    expect(maps).not.toContain('A GAIN');
    const heat = read(
      { 'g-1': { before: 6, table: 6.15, after: 2 }, 'g-2': { before: 6, toData: 1.95, table: 4.6, after: 2, ahead: true, heat: 3 }, 'g-3': { before: 6, table: 6.2, after: 2 } },
      { 'g-1': 'as built', 'g-2': SET, 'g-3': 'as built' },
    );
    expect(heat).toContain('NOT AT THE SAME HEAT');
  });
});
