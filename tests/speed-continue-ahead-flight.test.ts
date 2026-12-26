// What reading the saved war while the opening screen is looked at gives whoever presses CONTINUE (the thread
// "Continue making the whole game faster", 26 December 2026: tc.Speed.ContinueAhead, 0 as it comes). The rules are
// asked which map the war was saved on and then read it; the game's own thread stood 122 to 540 ms for what comes
// before the laying in the MacBook Air's whole-world openings of 24 December (276 at the median). night-speed.sh's
// piece speed-continueahead presses CONTINUE at the first opening screen of four launches, without, with, with and
// without the switch, and continuespan.py reads the job ReadSavedWar.
// Held here: the piece flies by name only and only in a game that has the switch; it opens no war by its file; the save
// it borrows is the test runs' own, never one of the player's, is laid there anew at every launch (a month's end writes
// over it, and a launch somebody disturbed is flown again) and is put back as it was; the reader tells a gain put into
// made-up launches, counts none whose head start was thrown away or idle, and says so where the war is not the same.
// @ts-ignore (node's own modules: the test reads the night's script from the tree and runs the reader)
import { spawnSync } from 'node:child_process';
// @ts-ignore
import { existsSync, mkdirSync, mkdtempSync, readFileSync, readdirSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand';
const tools = `${root}/Tools/speed_night`;
const campaign = `${root}/Source/TheaterCommand/Campaign`;
const night: string = readFileSync(`${tools}/night-speed.sh`, 'utf8');
const fn = night.slice(night.indexOf('CONTAHEAD="$(dirname "$0")/continue_ahead"'), night.indexOf('\n# the rules begun before the campaign table (25 Dec;'));
const piece = night.slice(night.indexOf('  speed-continueahead) if'), night.indexOf('  speed-openwar)'));
const steps: string[] = readFileSync(`${tools}/continue_ahead/continue-ahead.steps.txt`, 'utf8').split('\n').filter((l: string) => l && !l.startsWith('#'));

type How = 'as built' | 'taken' | 'thrown' | 'half' | 'cut';
type War = { month: string; treasury: number; corps: number; fleets: number; stamp: number };
const WAR: War = { month: 'September 1943', treasury: 812.4, corps: 122, fleets: 6, stamp: 81273 };
const LATER: War = { ...WAR, month: 'October 1943', stamp: 99120 };

/** A made-up launch in the game's own words: its log and its steps.jsonl. */
function launch(how: How, read: number, lay: number, opened = WAR, ended = LATER): [string, string] {
  let at = Date.UTC(2026, 11, 28, 4, 30, 9);
  const log: string[] = [], told: string[] = [];
  const say = (text: string, ms = 16): void => {
    at += ms;
    const stamp = new Date(at).toISOString().replace(/-/g, '.').replace('T', '-').replace(/:/g, '.').replace(/\.(\d{3})Z$/, ':$1');
    log.push(`[${stamp}][ 12]LogTheater: Display: ${text}`);
  };
  const long = (game: number, jobs: string): void => say(`Speed: a long frame, ${Math.min(400, Math.round(game))} ms (game ${game.toFixed(1)}, draw 8.0, graphics chip 14.0 ms); its jobs in ms (inner jobs counted in their outer ones too): ${jobs}`);
  const step = (n: number, verb: string, target: string, verdict: string, after: War | null): void => {
    say(`Steps: ${n} (line ${n + 10}) ${verb} ${target}: ${verdict}`, 1200);
    told.push(JSON.stringify({ n, line: n + 10, verb, target, after, verdict }));
  };
  long(2900, 'none of the timed jobs'); // (the launch's own: not the opening screen's under the head start)
  if (how !== 'as built') {
    say('Continue ahead: the saved war on the opening screen is told to the rules while the screen is looked at (tc.Speed.ContinueAhead): 2659527 characters; first they are asked which map it was saved on');
    long(38.9, 'none of the timed jobs');
    if (how !== 'half') say('Continue ahead: the saved war can be laid on this table (the rules said which map in 71 ms), and they read the war itself now', 90);
  }
  step(1, 'open-page', 'region', 'DEAD', null);
  if (how !== 'cut') {
    if (how === 'taken') say('Continue ahead: taken 5.61 s after it was begun; the rules had said which map in 71 ms and read the war in 214 ms while the opening screen was looked at, and 0 ms were left to wait for them');
    if (how === 'thrown') say('Continue ahead: what the rules were told ahead is not used (the rules were told something else meanwhile; they had read the war). A saved war is read when it is continued, as before.');
    if (how === 'half') say('Continue ahead: which map the saved war was saved on is taken (asked in 71 ms, 0 ms left to wait); the war itself was not read ahead and is read now, as before');
    long(read + lay + 60, `LayOutWar ${lay.toFixed(1)}, Rules 310.0, ReadSavedWar ${read.toFixed(1)}, SetLand 240.1`);
    step(2, 'press', 'CONTINUE', 'DID', opened);
    long(700, 'FinishMonth 640.0'); // (the month's end is no part of it)
    step(3, 'end-month', '', 'DID', ended);
  }
  return [`${log.join('\n')}\n`, `${told.join('\n')}\n`];
}

function reads(flights: Array<[string, string, [string, string]]>): string {
  const folder = mkdtempSync(join(tmpdir(), 'continue-ahead-'));
  for (const [name, , [log, told]] of flights) {
    writeFileSync(join(folder, `${name}.log`), log);
    writeFileSync(join(folder, `${name}.steps.jsonl`), told);
  }
  const ran = spawnSync('python3', ['-I', `${tools}/continuespan.py`, folder, ...flights.map(([name, asked]) => `${name}=${asked}`)], { encoding: 'utf8' });
  expect(ran.status, ran.stderr).toBe(0);
  return ran.stdout;
}
const last = (said: string): string => said.trim().split('\n').pop()!;

const ON = 'tc.Speed.ContinueAhead=2';

describe('the saved war read while the opening screen is looked at, priced by CONTINUE (speed-continueahead)', () => {
  it('flies by name only, four launches, and only in a game that has the switch', () => {
    const list = night.match(/^\[ \$# -gt 0 \] \|\| set -- (.+)$/m);
    expect(list![1]).not.toContain('speed-continueahead');
    expect(night).toMatch(/^#   speed-continueahead 7 min BY NAME ONLY/m);
    expect(piece).toContain('speed-continueahead) if ! has "tc.Speed.ContinueAhead" Campaign/CampaignSession.cpp; then out "$n"');
    expect(piece).toContain('else once "$NOW$n" continueahead "$n"; fi;;');
    expect(fn.length).toBeGreaterThan(2000);
    // (without first and last: neither way has only the launches that came first)
    expect(fn).toContain('for way in - C C -; do');
    // (2: 1 is for the player's hand and does nothing in a run of steps)
    expect(fn.match(/-TheaterSet=[^;\s]+/g)).toEqual(['-TheaterSet=tc.Speed.ContinueAhead=2']);
    expect(fn).toContain('-TheaterR2RowsAsShipped -TheaterWorld -TheaterFar "${@:2}"');
    // (the Mac's bash is 3.2: a case inside $( ) does not parse there)
    expect(fn).not.toMatch(/\$\([^)]*\bcase\b/);
    expect(fn).toContain('*"NO READING"*)');
    expect(fn).toContain('*"THE SWITCH STAYS 0"*) c=1;;');
  });

  it('presses CONTINUE at the first opening screen and opens no war by its file', () => {
    expect(steps[0]).toBe('open-page\tregion');
    expect(steps[1]).toBe('press\tCONTINUE\tdoes');
    expect(steps.some((l) => /^(load|start)\t/.test(l))).toBe(false);
    expect(steps.filter((l) => l.startsWith('end-month'))).toHaveLength(2);
    expect(readFileSync(`${campaign}/CampaignHUD.cpp`, 'utf8')).toContain('MakeDoorButton(TEXT("CONTINUE"), TEXT("ENTER")');
  });

  it("borrows the test runs' own save, never one of the player's, and puts it back as it was", () => {
    // (the game: a run with -TheaterShots= keeps its whole-world war in this file, and "take" is such a run)
    expect(readFileSync(`${campaign}/CampaignGameMode.cpp`, 'utf8')).toContain('bPictures ? TEXT("campaign-pictures-whole.json") : TEXT("campaign-whole.json")');
    expect(fn.match(/240 take /g)).toHaveLength(1);
    expect(fn.match(/Saved\/Campaign[^"]*/g)).toEqual(['Saved/Campaign/campaign-pictures-whole.json']);
    for (const his of ['campaign.json', 'campaign-whole.json', 'options.json', 'lessons-runs.json', 'Saves']) expect(fn, his).not.toContain(his);
    // The functions themselves, with a stand-in for the flight that ends a month (writes over the save) and is
    // disturbed once: begun again by itself, it must find the late war, not October's.
    const fly = `fly() { shift; local n="$1" k=1; while [ $k -le 2 ]; do echo begun > "$D/logs/$n.log"; sleep 0.5; echo "$n-$k $(cat "$CONTSAVE")" >> "$D/saw"; echo October > "$CONTSAVE"
      [ $k = 1 ] && [ "$n" = p-2 ] && mv "$D/logs/$n.log" "$D/logs/$n-void1.log" || k=2; k=$((k + 1)); done; mkdir -p "$D/shots/$n"; : > "$D/shots/$n/steps.jsonl"; }`;
    const run = (before: string | null, cut: string | null): { saw: string; files: Record<string, string>; aside: boolean } => {
      const room = mkdtempSync(join(tmpdir(), 'continue-save-'));
      for (const d of ['logs', 'shots', 'months', 'cont', 'o', 'p/Saved/Campaign']) mkdirSync(join(room, d), { recursive: true });
      const saves = join(room, 'p/Saved/Campaign');
      for (const f of ['campaign.json', 'campaign-whole.json']) writeFileSync(join(saves, f), 'his');
      if (before !== null) writeFileSync(join(saves, 'campaign-pictures-whole.json'), before);
      if (cut !== null) { // (a flight cut short earlier: what stood there first waits aside)
        mkdirSync(join(room, 'continue-aside'));
        writeFileSync(join(room, 'continue-aside', 'save.json'), cut);
      }
      writeFileSync(join(room, 'cont', 'continue-ahead.steps.txt'), 'x');
      writeFileSync(join(room, 'months', 'war.json'), 'late');
      const own = fn.slice(fn.indexOf('CONTSAVE='));
      writeFileSync(join(room, 'fn.sh'), `D="${room}"; P="${room}/p"; O="${room}/o"; T="${root}/Tools"; TC="${room}"; END=9999999999; CONTPOLL=0.1; CONTAHEAD="${room}/cont"; MONTHS="${room}/months"\nclean() { cat; }\ngunzip() { cat "${room}/months/war.json"; }\n${fly}\n${own}\ncontinueahead p\n`);
      const ran = spawnSync('bash', [join(room, 'fn.sh')], { encoding: 'utf8' });
      expect(ran.stdout, ran.stderr).toContain('NO READING');
      const files: Record<string, string> = {};
      for (const f of readdirSync(saves)) files[f] = readFileSync(join(saves, f), 'utf8');
      return { saw: readFileSync(join(room, 'saw'), 'utf8'), files, aside: existsSync(join(room, 'continue-aside')) };
    };
    const had = run('there', null);
    expect(had.saw.trim().split('\n')).toEqual(['p-1-1 late', 'p-2-1 late', 'p-2-2 late', 'p-3-1 late', 'p-4-1 late']);
    expect(had.files).toEqual({ 'campaign.json': 'his', 'campaign-whole.json': 'his', 'campaign-pictures-whole.json': 'there' });
    expect(had.aside).toBe(false);
    expect(run(null, null).files).toEqual({ 'campaign.json': 'his', 'campaign-whole.json': 'his' });
    expect(run('October', 'first')).toMatchObject({ files: { 'campaign-pictures-whole.json': 'first' }, aside: false });
  }, 60_000);

  it('tells a gain that was put into made-up launches, by the one job and the war it opened', () => {
    const said = reads([
      ['f-1', 'as built', launch('as built', 290, 1350)],
      ['f-2', ON, launch('taken', 41, 1500)],
      ['f-3', ON, launch('taken', 44, 1080)],
      ['f-4', 'as built', launch('as built', 268, 1010)],
    ]);
    expect(said).toContain('f-1 (as built): ReadSavedWar 290, LayOutWar 1350, the whole stop 1700\n');
    expect(said).toContain(`f-2 (${ON}): ReadSavedWar 41, LayOutWar 1500, the whole stop 1601; taken 5.61 s after it was begun; which map 71 ms, the war read in 214 ms on the rules' own time, 0 ms left to wait; the longest frame of the opening screen meanwhile 39`);
    expect(said).toContain("after the month's end: the same war in every launch, to the letter of its save (October 1943, treasury 812.4, 122 corps, 6 fleets, stamp 99120)");
    expect(said).toContain('== SO, before the war is laid: 268 to 290 ms without it (2 launches), 41 to 44 with it (2)');
    expect(last(said)).toBe('== A GAIN OF 236 ms WHENEVER CONTINUE IS PRESSED');
    const same = reads([['f-1', 'as built', launch('as built', 290, 1350)], ['f-2', ON, launch('taken', 280, 1300)]]);
    expect(last(same)).toBe('== NOT TO BE TOLD (the two overlap, or lie within 25 ms of each other)');
    const worse = reads([['f-1', 'as built', launch('as built', 290, 1350)], ['f-2', ON, launch('taken', 390, 1300)]]);
    expect(last(worse)).toBe('== A LOSS OF 100 ms');
  });

  it('says so where the war is another one, and then the switch stays 0', () => {
    const other = reads([
      ['f-1', 'as built', launch('as built', 290, 1350)],
      ['f-2', ON, launch('taken', 41, 1500, WAR, { ...LATER, stamp: 5 })],
      ['f-3', 'as built', launch('as built', 268, 1010)],
    ]);
    expect(other).toContain('after CONTINUE: the same war in every launch');
    expect(other).toContain("== AFTER THE MONTH'S END: ANOTHER WAR WITH THE SWITCH: October 1943, treasury 812.4, 122 corps, 6 fleets, stamp 5; without it");
    expect(last(other)).toBe('== THE SWITCH STAYS 0: the war is not the same with it');
    // (months that differ without the switch too say nothing of it)
    const loose = reads([
      ['f-1', 'as built', launch('as built', 290, 1350, WAR, { ...LATER, stamp: 6 })],
      ['f-2', ON, launch('taken', 41, 1500, WAR, { ...LATER, stamp: 5 })],
      ['f-3', 'as built', launch('as built', 268, 1010)],
    ]);
    expect(loose).toContain('the launches WITHOUT the switch differ among themselves, so nothing is said of it');
    expect(last(loose)).toBe('== A GAIN OF 238 ms WHENEVER CONTINUE IS PRESSED, once somebody has seen that the war is the same');
    // (a launch without the switch that opened a war of its own, a save written over, is left out by itself)
    const stray = reads([
      ['f-1', 'as built', launch('as built', 290, 1350)],
      ['f-2', ON, launch('taken', 41, 1500)],
      ['f-3', 'as built', launch('as built', 268, 1010)],
      ['f-4', 'as built', launch('as built', 90, 1010, LATER)],
    ]);
    expect(stray).toContain('f-4 (as built): ReadSavedWar 90, LayOutWar 1010, the whole stop 1160. ANOTHER SAVED WAR WAS OPENED (October 1943');
    expect(stray).toContain('268 to 290 ms without it (2 launches)');
  });

  it('counts a launch by what its log says, and says NO READING without a launch each way', () => {
    const said = reads([
      ['f-1', 'as built', launch('as built', 290, 1350)],
      ['f-2', ON, launch('thrown', 300, 1100)],
      ['f-3', ON, launch('as built', 280, 1100)],
      ['f-4', ON, launch('half', 180, 1100)],
      ['f-5', ON, launch('cut', 0, 0)],
    ]);
    expect(said).toContain('WHAT WAS READ AHEAD WAS THROWN AWAY (the rules were told something else meanwhile; they had read the war)');
    expect(said).toMatch(/f-3 .*THE SWITCH DID NOT ACT \(asked for, and nothing was begun\)/);
    expect(said).toMatch(/f-4 .*ONLY THE MAP WAS ASKED AHEAD/);
    expect(said).toMatch(/f-5 .*CONTINUE was never pressed/);
    expect(last(said)).toBe('== NO READING: 0 launches with the war read ahead and 1 without it; one each is the least');
  });

  it("reads the game's own lines, where the tree has the switch", () => {
    const game: string = readFileSync(`${campaign}/CampaignSession.cpp`, 'utf8') + readFileSync(`${campaign}/CampaignGameMode.cpp`, 'utf8');
    // (the whole-game thread's branch is not in this tree until the update's manager joins it: then these hold the
    // reader to the game's words)
    if (!game.includes('tc.Speed.ContinueAhead')) return;
    for (const words of [
      'Continue ahead: the saved war on the opening screen is told to the rules while the screen is looked at (tc.Speed.ContinueAhead): %d characters',
      'Continue ahead: the saved war can be laid on this table',
      'Continue ahead: taken %.2f s after it was begun; the rules had said which map in %.0f ms and read the war in %.0f ms while the opening screen was looked at, and %.0f ms were left to wait for them',
      'Continue ahead: which map the saved war was saved on is taken (asked in %.0f ms, %.0f ms left to wait)',
      'Continue ahead: what the rules were told ahead is not used (%s; %s). A saved war is read when it is continued, as before.',
      'Continue ahead: the saved war is not read ahead, since CONTINUE would not lay it (%s)',
      'THEATER_SPEED_SCOPE(ReadSavedWar)',
    ]) expect(game, words).toContain(words);
  });
});
