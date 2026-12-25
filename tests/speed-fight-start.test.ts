// Does the picture stand still as a land fight begins? A reader for any log of the game (25 December 2026).
// The cure for the one-second freeze at a fight's start (tc.Speed.WarmField, row warmfield) was judged on step runs of
// one battle, and on the night of 25 December that battle froze neither with it nor without. Brian picked "Add the fix
// on Saturday" on a card whose terms were "only if that night's test on your Mac shows the same": so what decides is
// whether the fights he plays freeze. Tools/speed_night/fightstart.py reads the first moments of every land battle in
// every log it is given, a test flight's or a sitting he played himself, from the game's own long-frame lines: the
// fight's beginning, the first thing knocked down, the film's first close cut. Held here: its verdicts on made-up
// logs, that a test's own looks and stills are not taken for the game's stops, and that every line it reads is still
// written by the game's sources in those words. Nothing here judges a flight.
// @ts-ignore (node's own modules: the test reads the game's sources and runs the Mac's Python tool)
import { spawnSync } from 'node:child_process';
// @ts-ignore
import { mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join } from 'node:path';
// @ts-ignore
import { gzipSync } from 'node:zlib';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand';
const source = `${root}/Source/TheaterCommand`;
const tool = `${root}/Tools/speed_night/fightstart.py`;
const reader: string = readFileSync(tool, 'utf8');
const python: string = String(spawnSync('sh', ['-c', 'command -v python3'], { encoding: 'utf8' }).stdout).trim();

const two = (n: number): string => String(n).padStart(2, '0');
let frameNo = 0;
// (a log line stamped t seconds after 23:59:40, so that a battle runs over midnight)
function line(t: number, text: string): string {
  const d = new Date(Date.UTC(2026, 11, 24, 23, 59, 40) + Math.round(t * 1000));
  frameNo += 1;
  return `[${d.getUTCFullYear()}.${two(d.getUTCMonth() + 1)}.${two(d.getUTCDate())}-${two(d.getUTCHours())}.${two(d.getUTCMinutes())}.${two(d.getUTCSeconds())}:`
    + `${String(d.getUTCMilliseconds()).padStart(3, '0')}][${String(frameNo % 1000).padStart(3, ' ')}]LogTheater: Display: ${text}`;
}
const long = (t: number, ms: number, more: { look?: boolean; clear?: number } = {}): string => line(t,
  `Speed: a long frame, ${ms} ms (game ${ms - 20}.0, draw 9.0, graphics chip 11.0 ms)${more.look ? " [beside the step player's look]" : ''}; `
  + `its jobs in ms (inner jobs counted in their outer ones too): Slate 2.0${more.clear ? `, EngineClearOut ${more.clear.toFixed(1)}` : ''}`);
const opened = (t: number, place: string): string => line(t, `Land battle: ${place} opened: the ground built in 0.93 s and laid in 3.83 s, the men in 1.37 s (0), the tanks in 0.40 s (0)`);
const closed = (t: number): string => line(t, 'Land battle (live): the setup step closed; the clock runs');
const enter = (t: number): string => line(t, 'Steps: 10 (line 25) land-key enter: DID');
const down = (t: number, battle: number, trees: number, shrubs = 0): string => line(t,
  `Land battle: driven through so far, battle ${battle} s: ${trees} trees and poles, ${shrubs} hedge shrubs and bushes, 0 fences and gates down, 0 banks torn; drawn by 1 copies of their own`);
const cut = (t: number, battle: number, kind: string): string => line(t, `Land battle: the film cuts at ${battle.toFixed(2)} s of battle: a ${kind} shot of 43, the film's last left for asked; the lens at 1 2 3`);
const hung = (t: number): string => line(t, 'Land battle: the opening hung 6 sheets and 2 fallen copies round the eye for 0.40 s (24 frames, the picture dark)');
const ended = (t: number): string => line(t, 'Land battle: ended at 190 s: 11937 rounds played');

function run(logs: Record<string, string | Uint8Array>, extra: string[] = []): string {
  const dir: string = mkdtempSync(join(tmpdir(), 'speed-fight-start-'));
  const paths = Object.keys(logs).map((name: string) => {
    const body = logs[name];
    writeFileSync(join(dir, name), typeof body === 'string' ? body + '\n' : body);
    return join(dir, name);
  });
  const done = spawnSync(python, ['-I', tool, ...paths, ...extra], { encoding: 'utf8' });
  expect(done.status, String(done.stderr)).toBe(0);
  return String(done.stdout);
}

// A fight he commands, as the Mac logged Vinnitsa on 24 December without the cure: the setup step closes 30 s after
// the field opened, the first tree falls 1.8 s later, and the picture stands in a row of long frames around it.
const froze = [
  line(0, 'Speed: the log is on'),
  long(4, 180),
  opened(10, 'vinnitsa-1944'),
  long(10.2, 400),
  long(25, 140),
  closed(40),
  long(41.53, 267),
  down(41.78, 1, 1),
  long(41.79, 247, { clear: 230 }),
  long(42.41, 358),
  long(43.33, 214),
  cut(44, 9.66, 'open'),
  cut(47, 19.4, 'track'),
  long(47.26, 120),
  long(120, 150),
  ended(200),
  long(203, 300),
].join('\n');
// The same fight with the cure: the opening hung its sheets, one short hitch is left at the first close cut.
const cured = [
  line(0, 'Speed: the log is on'),
  opened(10, 'vinnitsa-1944'),
  hung(11),
  long(10.2, 400),
  closed(40),
  down(41.78, 1, 1),
  cut(47, 19.4, 'track'),
  long(47.3, 115),
  ended(200),
].join('\n');

describe('the first moments of a land fight on made-up logs (fightstart.py)', () => {
  it.skipIf(!python)('finds the freeze at the fight\'s beginning and at the first fallen tree, and only a hitch at the first close cut', () => {
    const out = run({ 'froze.log': froze });
    expect(out).toContain('vinnitsa-1944: opened 10 s into the log, the cure off (nothing hung at the opening)');
    // (the field's own coming up, and the stop after the battle's end, are no part of any verdict)
    expect(out).toContain('as the field came up and stood (30 s): 2 frames of 100 ms or more, 540 ms together, the worst 400 ms');
    expect(out).toContain('THE FIGHT BEGINS: A FREEZE (358 ms the worst), 30.0 s after the field opened (the setup step closed), judged for 10 s: 5 frames of 100 ms or more, 1206 ms together, the worst 358 ms');
    expect(out).toContain('THE FIRST THING KNOCKED DOWN: A FREEZE (358 ms the worst), 31.8 s after the field opened (1 trees and poles, 0 shrubs, 0 fences), judged for 4 s: 4 frames of 100 ms or more, 1086 ms together, the worst 358 ms');
    // (the opening's wide shot is no close cut: the track shot three seconds later is)
    expect(out).toContain("THE FILM'S FIRST CLOSE CUT: A HITCH (120 ms the worst), 37.0 s after the field opened (a track shot), judged for 3 s: 1 frames of 100 ms or more, 120 ms together, the worst 120 ms");
    expect(out).toContain("[the engine's clear-out 230 ms]");
    expect(out).toContain('the rest of the battle (160 s): 1 frames of 100 ms or more, 150 ms together, the worst 150 ms');
    expect(out).not.toContain('300 ms');
    expect(out).toContain('without the cure: 1 of 1 fights froze at one of their first moments');
  });

  it.skipIf(!python)('reads the cure from the opening\'s own line, and sets fights side by side', () => {
    const out = run({ 'froze.log': froze, 'cured.log': cured });
    expect(out).toContain('the cure ON (6 sheets and 2 fallen copies hung at the opening)');
    expect(out).toMatch(/THE FIGHT BEGINS: A HITCH \(115 ms the worst\),[^\n]*: 1 frames of 100 ms or more, 115 ms together, the worst 115 ms\n/);
    expect(out).toMatch(/THE FIRST THING KNOCKED DOWN: SMOOTH,[^\n]*: 0 frames of 100 ms or more\n/);
    expect(out).toContain('All 2 fights side by side');
    expect(out).toMatch(/froze\.log\s+vinnitsa-1944\s+off\s+FREEZE 358\s+FREEZE 358\s+hitch 120/);
    expect(out).toMatch(/cured\.log\s+vinnitsa-1944\s+on\s+hitch 115\s+smooth\s+hitch 115/);
    expect(out).toContain('without the cure: 1 of 1 fights froze at one of their first moments');
    expect(out).toContain('with the cure: 0 of 1 fights froze at one of their first moments');
  });

  it.skipIf(!python)('does not take the test\'s own looks and stills for the game\'s stops', () => {
    const walked = [
      line(0, 'Speed: the log is on'),
      opened(10, 'normandy-1944'),
      closed(30),
      // three looks of the step player inside a second, and two stills the walk's script asked for
      long(31.0, 170, { look: true }),
      long(31.4, 165, { look: true }),
      long(31.8, 172, { look: true }),
      line(35.0, 'Land battle (script): still 04-his-line at 5.0 s of battle'),
      long(35.2, 176),
      line(37.0, "Land battle: the general's view has a still asked of it at 7.00 s of battle: a low shot of 3, the film's last left for asked"),
      long(37.3, 181),
      down(38, 8, 0, 1),
      ended(200),
    ].join('\n');
    const out = run({ 'walked.log': walked });
    expect(out).toMatch(/THE FIGHT BEGINS: SMOOTH,[^\n]*: 0 frames of 100 ms or more; beside the test's own looks and stills 5 more, 864 ms together\n/);
    expect(out).toContain("[beside the test's own look]");
    expect(out).toMatch(/walked\.log\s+normandy-1944\s+off\s+smooth\s+smooth\s+-/);
    expect(out).toContain('without the cure: 0 of 1 fights froze');
  });

  it.skipIf(!python)('calls three stops of a tenth of a second inside one second a freeze, and two a hitch', () => {
    const row = (gap: number): string => [
      line(0, 'Speed: the log is on'), opened(10, 'orel-1943'), closed(30),
      long(33.0, 110), long(33.3, 120), long(33.0 + gap, 130), ended(100),
    ].join('\n');
    expect(run({ 'row.log': row(0.9) })).toMatch(/THE FIGHT BEGINS: A FREEZE \(130 ms the worst\),[^\n]*: 3 frames of 100 ms or more, 360 ms together, the worst 130 ms\n/);
    expect(run({ 'apart.log': row(4.0) })).toMatch(/THE FIGHT BEGINS: A HITCH \(130 ms the worst\),[^\n]*: 3 frames of 100 ms or more, 360 ms together, the worst 130 ms\n/);
    // (frames under a tenth of a second are the pace's business, not a stop's)
    const mild = [line(0, 'Speed: the log is on'), opened(10, 'orel-1943'), closed(30), long(33, 60), long(33.1, 80), long(33.2, 99), ended(100)].join('\n');
    expect(run({ 'mild.log': mild })).toMatch(/THE FIGHT BEGINS: SMOOTH,[^\n]*: 0 frames of 100 ms or more\n/);
  });

  it.skipIf(!python)('judges a step run from the player\'s Enter and a recorded battle from two seconds after its opening', () => {
    const steps = [line(0, 'Speed: the log is on'), opened(10, 'field'), enter(43.5), long(45, 240), ended(200)].join('\n');
    expect(run({ 'steps.log': steps })).toContain("THE FIGHT BEGINS: A FREEZE (240 ms the worst), 33.5 s after the field opened (the step player's Enter)");
    const recorded = [
      line(0, 'Speed: the log is on'), opened(10, 'field'),
      long(10.2, 400), long(11.0, 400),
      cut(11.2, 0.51, 'open'),
      cut(20.3, 18.56, 'track'), long(20.6, 291), long(20.8, 227),
      down(20.8, 19, 20, 18),
      ended(200),
    ].join('\n');
    const out = run({ 'recorded.log': recorded });
    expect(out).toContain('as the field came up and stood (2 s): 2 frames of 100 ms or more, 800 ms together, the worst 400 ms');
    expect(out).toMatch(/THE FIGHT BEGINS: A FREEZE \(291 ms the worst\), 2\.0 s after the field opened \(no setup step: counted from 2 s after the opening\)[^\n]*: 2 frames of 100 ms or more, 518 ms together, the worst 291 ms\n/);
    // (the game's first count of things down never comes in a battle's first ten seconds, so one that early is late)
    expect(out).toContain("THE FIRST THING KNOCKED DOWN: A FREEZE (291 ms the worst), 10.8 s after the field opened (20 trees and poles, 18 shrubs, 0 fences; THE GAME'S FIRST COUNT, which waits for a battle's tenth second: they may have fallen earlier)");
    expect(out).toContain("THE FILM'S FIRST CLOSE CUT: A FREEZE (291 ms the worst), 10.3 s after the field opened (a track shot)");
  });

  it.skipIf(!python)('reads every battle of a sitting, over midnight, and one that the log leaves unfinished', () => {
    const sitting = [
      line(0, 'Speed: the log is on'),
      opened(10, 'kursk-1943'), closed(25), long(26, 210), ended(60),
      long(70, 500),
      opened(100, 'kiev-1943'), closed(130), long(133, 104),
    ].join('\n');
    const out = run({ 'session-2026-12-24_18-59-40.log': sitting });
    expect(out).toMatch(/kursk-1943: opened 10 s into the log, the cure off \(nothing hung at the opening\)\n/);
    expect(out).toContain('kiev-1943: opened 100 s into the log, the cure off (nothing hung at the opening); THE LOG ENDS INSIDE THE BATTLE');
    expect(out).toMatch(/kursk-1943\s+off\s+FREEZE 210\s+-\s+-/);
    expect(out).toMatch(/kiev-1943\s+off\s+hitch 104\s+-\s+-/);
    expect(out).toContain('without the cure: 1 of 2 fights froze at one of their first moments');
    // (the stop between the battles, on the campaign's table, belongs to neither)
    expect(out).not.toContain('500 ms');
  });

  it.skipIf(!python)('reads a packed log as it is, and says plainly what it could not read', () => {
    const packed = run({ 'froze.log.gz': gzipSync(froze + '\n') });
    expect(packed).toMatch(/froze\.log\.gz\s+vinnitsa-1944\s+off\s+FREEZE 358/);
    const out = run({ 'table.log': [line(0, 'Speed: the log is on'), long(5, 300)].join('\n'), 'notes.txt': 'no stamps here' }, ['/nowhere/at-all.log']);
    expect(out).toContain('table.log:\n  no land battle opened in this log');
    expect(out).toContain('notes.txt: no stamped line in it');
    expect(out).toContain('at-all.log: NOT READ (No such file or directory)');
    expect(out).not.toContain('side by side');
    const none = spawnSync(python, ['-I', tool], { encoding: 'utf8' });
    expect(none.status).toBe(2);
    expect(String(none.stdout)).toContain('python3 -I fightstart.py <log> [<log> ...]');
  });
});

describe('the lines the reader goes by, as the game writes them', () => {
  const read = (file: string): string => readFileSync(`${source}/${file}`, 'utf8');
  it('a fight he commands begins as the setup step closes; a step run at the player\'s Enter', () => {
    expect(read('Battle/LandBattleLive.cpp')).toContain('TEXT("Land battle (live): the setup step closed; the clock runs")');
    expect(reader).toContain("CLOSED = 'the setup step closed; the clock runs'");
    expect(read('Campaign/CampaignStepPlayer.cpp')).toContain('TEXT("Steps: %d (line %d) %s %s: %s%s")');
    expect(read('Campaign/CampaignStepPlayer.cpp')).toContain('Step.Verb == TEXT("land-key")');
  });
  it('the field\'s opening, the battle\'s end and the cure\'s own line', () => {
    const battle = read('Battle/LandBattle.cpp');
    expect(battle).toContain('TEXT("Land battle: %s opened: the ground built in');
    expect(battle).toContain('TEXT("Land battle: ended at %.0f s');
    expect(read('Battle/LandBattleWarm.cpp')).toContain('TEXT("Land battle: the opening hung %d sheets and %d fallen copies');
  });
  it('the first count of things down, which the game holds back for a battle\'s first ten seconds', () => {
    const topple = read('Battle/LandBattleTopple.cpp');
    expect(topple).toContain('TEXT("Land battle: driven through so far, battle %.0f s: %d trees and poles, %d hedge shrubs and bushes, %d fences and gates down');
    expect(topple).toContain('RealT - FelledToldAt >= 10.0');
    expect(topple).toMatch(/FelledMsMost = FelledToldAt = 0\.0;/);
    expect(reader).toContain('COUNT_AFTER = 13.0');
  });
  it('the film\'s cuts and the stills a test asks for, on one line of the battle', () => {
    const battle = read('Battle/LandBattle.cpp');
    expect(battle).toContain('TEXT("Land battle: %s %s at %.2f s of battle: a %s shot of %d,');
    expect(battle).toContain('bOwnView ? TEXT("the general\'s view") : TEXT("the film"), bFilmCut ? TEXT("cuts") : bStillAsked ? TEXT("has a still asked of it") : TEXT("stands")');
    expect(read('Battle/LandBattleCommand.cpp')).toContain('TEXT("Land battle (script): still %s at %.1f s of batt');
    // (the opening's wide shots show nothing near: the reader's names for them are the film's own)
    const eye = read('Battle/LandEye.cpp') + read('Battle/LandEye.h');
    for (const kind of ['open', 'wide', 'track', 'low', 'watch', 'tank']) {
      expect(eye, kind).toContain(`"${kind}"`);
    }
    expect(reader).toContain("WIDE = ('open', 'wide')");
  });
  it('a long frame, and the mark of a frame beside the step player\'s look', () => {
    const speed = read('Campaign/TheaterSpeed.cpp');
    expect(speed).toContain('TEXT("Speed: a long frame, %.0f ms (game %.1f, draw %.1f, graphics chip %.1f ms)%s; its jobs in ms');
    expect(speed).toContain('bBeside ? TEXT(" [beside the step player\'s look]") : TEXT("")');
    expect(speed).toContain('EngineClearOut');
  });
  it('the reader writes nothing and stays a reader', () => {
    expect(reader).not.toMatch(/open\([^)]*['"][wa]b?['"]/);
    expect(reader).not.toMatch(/\bos\.(remove|unlink|rename|system)|subprocess|shutil/);
  });
});

describe('the night script prints the verdict under the freeze pair', () => {
  const night: string = readFileSync(`${root}/Tools/speed_night/night-speed.sh`, 'utf8');
  const pipes: string = night.slice(night.indexOf('\npipes() {'), night.indexOf('\nwired() {'));
  it('looks for the reader beside itself or in the kit, and says so where it is missing', () => {
    expect(pipes).toContain('f="$(dirname "$0")/fightstart.py"; [ -e "$f" ] || f="$D/tool/fightstart.py"');
    expect(pipes).toContain('python3 -I "$f" "$O/gpu/$n.log"');
    expect(pipes).toContain('no fightstart.py beside this script or in $D/tool: read in the speed thread');
    // (the flight's own verdict is still what the piece returns)
    expect(pipes).toContain('no fightstart.py beside this script or in $D/tool: read in the speed thread"; fi; return $c; }\n');
  });
  it('keeps the lines its filter asks for in the reader\'s own words', () => {
    for (const words of ['the cure ON (', 'the cure off (', "'the fight begins'", "'the first thing knocked down'", "\"the film's first close cut\""]) {
      expect(reader, words).toContain(words);
    }
    expect(reader).toContain('what.upper()');
    expect(pipes).toContain(`grep -E "the cure (ON|off)|THE (FIGHT BEGINS|FIRST THING|FILM'S FIRST)" | cut -c1-250`);
    // (so the verdict has to stand at a line's beginning: the script cuts each line short)
    expect(reader).toContain("print('    %s: %s%s, %.1f s after the field opened (%s), judged for %.0f s: %s' % (");
  });
  it('says in its head what the verdict is and that the reader takes his own sittings', () => {
    expect(night).toContain('Under it the plain verdict of fightstart.py beside this script');
    expect(night).toContain('a sitting Brian played himself too: python3 -I fightstart.py <logs>');
  });
});
