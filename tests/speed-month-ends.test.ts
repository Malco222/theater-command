// How long a month's end keeps the player waiting late in a war, and what a long sitting leaves of the Mac's memory
// (speed thread, 25 December 2026). Late month ends on the whole world were reckoned at 13 to 29 s on the Mac and never
// timed there. Two pieces of the night's script time them: speed-monthwait flies the game over two saved wars and
// Tools/speed_night/monthends.py reads its log; speed-months-jsc (month_wait/months.py) asks the same months of the
// Mac's own JavaScript shell with the game shut, the installed rules beside the shorter wait. memmarks.py notes the
// game's own memory beside a flight that is flown anyway; whichcores.py notes on which of the Mac's cores the rules work
// while a month is played (quick ones, thrifty ones, how fast). Held here: the readers on logs of the test's own, the shell
// against the game's own doorway, and the pieces' guards and launch words. Nothing here judges a flight.
// @ts-ignore (node's own modules: the test writes small logs and runs the Mac's Python tools on them)
import { spawn, spawnSync } from 'node:child_process';
// @ts-ignore
import { createHash } from 'node:crypto';
// @ts-ignore
import { copyFileSync, existsSync, mkdirSync, mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join, resolve } from 'node:path';
// @ts-ignore
import process from 'node:process';
// @ts-ignore
import { gzipSync } from 'node:zlib';
import { describe, expect, it } from 'vitest';

const game = 'unreal/TheaterCommand';
const tools = `${game}/Tools/speed_night`;
const night: string = readFileSync(`${tools}/night-speed.sh`, 'utf8');
const months: string = readFileSync(`${tools}/month_wait/months.py`, 'utf8');
const steps: string = readFileSync(`${tools}/month_wait/month-wait.steps.txt`, 'utf8');
const host: string = readFileSync(`${game}/Source/TheaterCommand/Rules/RulesHost.cpp`, 'utf8');
const speed: string = readFileSync(`${game}/Source/TheaterCommand/Campaign/TheaterSpeed.cpp`, 'utf8');
const has = (what: string): boolean => spawnSync('sh', ['-c', `command -v ${what}`]).status === 0;
const python: boolean = has('python3');
const fresh = (): string => mkdtempSync(join(tmpdir(), 'month-ends-'));
const sha = (text: string): string => createHash('sha256').update(text).digest('hex');

describe('the months of a log (monthends.py)', () => {
  /** A log line at so many seconds past nine, in so many frames since the start (the log counts them to 999 and round again). */
  const at = (s: number, frame: number, text: string): string => {
    const ms = Math.round(s * 1000);
    return `[2026.12.27-09.0${Math.floor(ms / 60000)}.${String(Math.floor(ms / 1000) % 60).padStart(2, '0')}:${String(ms % 1000).padStart(3, '0')}][${String(frame % 1000).padStart(3, ' ')}]LogTheater: Display: ${text}\n`;
  };
  const read = (log: string): string => {
    const path = join(fresh(), 'game.log');
    writeFileSync(path, log);
    const run = spawnSync('python3', ['-I', `${tools}/monthends.py`, path], { encoding: 'utf8' });
    expect(run.status, run.stderr).toBe(0);
    return run.stdout;
  };

  it.skipIf(!python)('names the month, the rules\' seconds, and the pace of the map meanwhile over the turn of the frame count', () => {
    // 20 s at 50 frames a second from frame 900: the count goes round once inside the wait
    const out = read('Campaign data: 2067 regions\n' + at(0, 0, 'Campaign data: 2067 regions, 5 seas') + at(5, 850, 'Steps: 1 (line 14) load sui-1944-03-late-war.json: DID')
      + at(10, 900, 'something at the start of the wait') + at(15, 1150, 'Speed: a long frame, 48 ms (game 11.5)') + at(30, 1900, 'Speed: the rules took 20000.0 ms over endMonth')
      + at(30.2, 1901, 'Speed: a long frame, 212 ms (game 74.1)') + at(30.5, 1903, 'Bargains: the book for turn 56 read: 15 rows') + at(36, 2200, 'Speed: a long frame, 900 ms (later, not the new month)'));
    expect(out).toContain('1 month ended, a map of 2067 provinces');
    expect(out).toContain('March 1944      the rules took  20.0 s; 50 frames a second meanwhile, the longest 48 ms; laying the new month: the longest frame 212 ms   [sui-1944-03-late-war]');
  });

  it.skipIf(!python)('says so where a wait is too short to count, or the month has no name', () => {
    const out = read(at(1, 10, 'x') + at(9, 400, 'Speed: the rules took 300.0 ms over endMonth') + at(9.4, 420, 'Speed: the rules took 250.0 ms over endMonth'));
    expect(out).toContain('2 months ended');
    expect(out).toContain('a month without a name the rules took   0.3 s; too short to count its frames; laying the new month: no long frame');
  });

  it('goes by the words the game prints', () => {
    expect(speed).toContain('Speed: the rules took %.1f ms over %s');
    expect(speed).toContain('TEXT("Speed: a long frame, %');
    expect(readFileSync(`${game}/Source/TheaterCommand/Campaign/CampaignStepPlayer.cpp`, 'utf8')).toContain('TEXT("Steps: %d (line %d) %s %s: %s%s")');
  });
});

describe('the rules timed in the Mac\'s own shell (months.py)', () => {
  it('speaks to the shell through the game\'s own doorway, and tells the rules what the game tells them', () => {
    // (the game's text as C++ writes it: the lines of the loop, without the two that send log lines on)
    const theirs: string[] = host.slice(host.indexOf('HelperDoorway = TEXT('), host.indexOf('/** Text for the helper')).split('\n')
      .map((line: string) => /^\t\t"(.*)\\n"\)?;?$/.exec(line)?.[1]).filter((line: string | undefined): line is string => !!line)
      .map((line: string) => line.replace(/\\(["\\])/g, '$1'));
    expect(theirs.length).toBeGreaterThan(15);
    const kept = theirs.filter((line: string) => /readline\(\)|__line === undefined|__kind = |=== 'L'|=== 'E'|__at = |__r = TC|__out = __r|print\('='/.test(line));
    expect(kept.length).toBe(9);
    for (const line of kept) expect(months, line).toContain(line.trim());
    const session: string = readFileSync(`${game}/Source/TheaterCommand/Campaign/CampaignSession.cpp`, 'utf8');
    for (const told of ['TC_FAR', 'TC_HOME_FRONT', 'TC_BUILD_DOOR', 'TC_HOLD_ORDER']) {
      expect(session).toContain(`globalThis.${told} = 1;`);
      expect(months).toContain(`globalThis.${told} = 1;`);
    }
    for (const shell of ['Versions/Current/Helpers/jsc', 'JavaScriptCore.framework/Helpers/jsc']) {
      expect(host).toContain(shell);
      expect(months).toContain(shell);
    }
  });

  it.skipIf(!python || !has('git'))('times the rules and both changes to them over both wars, laid over the committed rules, and says when the wars part', () => {
    const run = (after: string): { out: string; status: number; left: boolean } => {
      const home = fresh(), project = join(home, game);
      mkdirSync(join(project, 'Content/Rules'), { recursive: true });
      mkdirSync(join(project, 'Source/TheaterCommand'), { recursive: true });
      mkdirSync(join(home, 'kit'));
      const old = ['var war;', 'var TC = { load: function (t) { war = JSON.parse(t); }, r2Ship: function (rows) { war = { turn: war.turn, rows: rows }; return null; },',
        '  view: function () { return { turn: war.turn, round: { bright: 0 } }; },', '  endMonth: function () { war.turn++; },', '  save: function () { return { text: JSON.stringify(war) }; } };'];
      writeFileSync(join(project, 'Content/Rules/campaign-rules.js'), old.join('\n'));
      writeFileSync(join(project, 'Source/TheaterCommand/Release2Ship.cpp'), '{ TEXT("a"), EKind::CampaignRule, TEXT(""), TEXT("A \\"quoted\\" word"), TEXT("arule"), true, TEXT("x") },\n{ TEXT("b"), EKind::CampaignRule, TEXT(""), TEXT(""), TEXT("brule"), false, TEXT("x") },\n');
      const git = (...words: string[]) => spawnSync('git', ['-C', home, '-c', 'user.name=t', '-c', 'user.email=t@t', '-c', 'commit.gpgsign=false', ...words], { encoding: 'utf8' });
      git('init', '-q'); git('add', '-A'); git('commit', '-q', '-m', 'the rules');
      const fast = [...old.slice(0, 3), `  endMonth: function () { war.turn++; ${after} },`, ...old.slice(4)];
      writeFileSync(join(home, 'kit/shorter-wait.patch.json'), JSON.stringify({ commit: git('rev-parse', 'HEAD').stdout.trim(), old_sha256: sha(old.join('\n')), new_sha256: sha(fast.join('\n')), replacements: [[3, 1, [fast[3]]]] }));
      // (the third round: a longer change, two places, packed; its wars must be the same too)
      const third = [...old.slice(0, 3), '  endMonth: function () { war.turn += 1; },', ...old.slice(4), 'var more;'];
      writeFileSync(join(home, 'kit/third-round.patch.json.gz'), gzipSync(JSON.stringify({ commit: '', old_sha256: sha(old.join('\n')), new_sha256: sha(third.join('\n')), replacements: [[3, 1, [third[3]]], [5, 0, ['var more;']]] })));
      for (const file of ['months.py', 'sui-1944-03-late-war.json.gz', 'ger-1943-09-late-war.json.gz']) copyFileSync(`${tools}/month_wait/${file}`, join(home, 'kit', file));
      // (a shell with the three words the doorway uses, on node)
      writeFileSync(join(home, 'shell.cjs'), [`const fs = require('fs'); let held = Buffer.alloc(0); const room = Buffer.alloc(1 << 20);`,
        `globalThis.readline = () => { for (;;) { const at = held.indexOf(10); if (at >= 0) { const s = held.subarray(0, at).toString(); held = held.subarray(at + 1); return s; }`,
        `  let n = 0; try { n = fs.readSync(0, room, 0, room.length, null); } catch (e) { if (e.code === 'EAGAIN') continue; } if (!n) return null; held = Buffer.concat([held, room.subarray(0, n)]); } };`,
        `globalThis.print = (s) => fs.writeSync(1, s + '\\n'); globalThis.load = (p) => (0, eval)(fs.readFileSync(p, 'utf8')); (0, eval)(fs.readFileSync(process.argv[2], 'utf8'));`].join('\n'));
      const done = spawnSync('python3', ['-I', join(home, 'kit/months.py'), project, join(home, 'out')], { encoding: 'utf8', env: { ...process.env, TC_RULES_SHELL: `node ${join(home, 'shell.cjs')}` } });
      expect(readFileSync(join(home, 'out/months.tsv'), 'utf8').trim().split('\n').length, done.stdout + done.stderr).toBe(13);
      return { out: done.stdout, status: done.status, left: ['old', 'new', 'third'].some((side) => existsSync(join(home, `out/rules-${side}.js`))) };
    };
    const same = run('');
    expect(same.status, same.out).toBe(0);
    expect(same.out).toContain('1 rules of the ship list on');
    expect(same.out.match(/the same war after it/g)?.length).toBe(4);
    expect(same.out.match(/as it is +[\d.]+  with the shorter wait +[\d.]+ \([\d.]+ times\)  with the third round too +[\d.]+ \([\d.]+ times\)/g)?.length).toBe(4);
    for (const named of ['Switzerland, idle  March 1944', 'Switzerland, idle  April 1944', 'Germany, played    September 1943', 'Germany, played    October 1943']) expect(same.out).toContain(named);
    expect(same.left).toBe(false);
    const parted = run('war.other = 1;');
    expect(parted.status).toBe(1);
    expect(parted.out.match(/NOT THE SAME WAR AFTER IT with the shorter wait$/gm)?.length).toBe(4);
  }, 60000);
});

describe('what a sitting leaves of the memory (memmarks.py)', () => {
  it.skipIf(!python)('a line for every war opened, the footprint against the one before, and whether it came to a level', () => {
    const t0 = Date.UTC(2026, 11, 27, 9, 0, 0) / 1000, rows: string[] = ['# memmarks 1'];
    for (let s = 0; s <= 120; s++) {
      rows.push(`${t0 + s}.0\town\twired=300;resident=${s < 40 ? 6000 : 9000};footprint=${s < 40 ? 7000 : 12000};most=${s < 40 ? 7100 : 12500}`);
      if (s === 5) rows.push(`${t0 + s}.0\tmark\ttable `);
      if (s === 30) rows.push(`${t0 + s}.0\tmark\tclear-out `);
      if (s === 40) rows.push(`${t0 + s}.0\tmark\twar usa-1942-02-before-japans-blow.json`, `${t0 + s + 6}.0\tlook\ttop PID MEM CMPRS PURG | 77 12G 2816M+ 12M`);
    }
    const dir = fresh();
    writeFileSync(join(dir, 'pacific.tsv'), rows.join('\n') + '\n');
    writeFileSync(join(dir, 'pacific.log'), '[2026.12.27-09.00.44:120][  7]LogTheater: Display: Speed: the engine\'s clear-out is owed, the game holding 9100 MB, 624 over its least\n');
    const out: string = spawnSync('python3', ['-I', `${tools}/memmarks.py`, 'table', join(dir, 'pacific.tsv'), join(dir, 'pacific.log')], { encoding: 'utf8' }).stdout;
    expect(out).toContain('pacific.tsv: 121 readings, 1 wars opened');
    expect(out).toMatch(/the table, no war yet +7000 +6000 +300/);
    expect(out).toMatch(/usa-1942-02-before-japans-blow\.json +12000 +\+5000 +9000 +2816 +300 +9100/);
    expect(out).toContain('the most it ever was: 12500 MB');
    expect(out).toContain('from 12000 to 12000 MB on average: level');
  });

  it.skipIf(!python || !has('ps'))('finds the game by its log\'s own path, notes what the log says, and ends with it', async () => {
    const dir = join(fresh(), 'Claude Game');
    mkdirSync(dir);
    const log = join(dir, 'pacific.log'), out = join(dir, 'speed/pacific.tsv');
    writeFileSync(join(dir, 'game.py'), 'import sys, time\nlog = open(sys.argv[1][8:], "w")\ntime.sleep(2.5)\nlog.write("[2026.12.27-09.00.00:000][  1]LogTheater: Campaign table built in 6.15 s: 0 labels\\n")\nlog.flush()\ntime.sleep(2.5)\n');
    const flown = spawn('python3', ['-I', join(dir, 'game.py'), `-abslog=${log}`]);
    // (not waited for in one go: an ended program stands in the machine's list until node has taken note of it)
    const watched = spawn('python3', ['-I', `${tools}/memmarks.py`, 'watch', log, out, '25', String(process.pid)]);
    const status = await new Promise((done: (code: number) => void) => watched.on('exit', done));
    flown.kill();
    expect(status).toBe(0);
    const noted: string = readFileSync(out, 'utf8');
    expect(noted).toContain(`the memory of process ${flown.pid} beside pacific.log (read only)`);
    expect(noted).toContain('no list of parts');
    expect(noted).toMatch(/\tmark\ttable/);
    expect(noted).toMatch(/\tend\tthe game ended\n$/);
  }, 30000);
});

describe('which cores the rules work on while he waits (whichcores.py)', () => {
  const read = (tsv: string[], log: string): string => {
    const dir = fresh();
    writeFileSync(join(dir, 'wait.cores.tsv'), ['# whichcores 1', ...tsv].join('\n') + '\n');
    writeFileSync(join(dir, 'wait.log'), log);
    const run = spawnSync('python3', ['-I', `${tools}/whichcores.py`, 'table', join(dir, 'wait.cores.tsv'), join(dir, 'wait.log')], { encoding: 'utf8' });
    expect(run.status, run.stderr).toBe(0);
    return run.stdout;
  };
  const t0 = Date.UTC(2026, 11, 27, 9, 0, 0) / 1000;
  const log = '[2026.12.27-09.00.08:000][400]LogTheater: Display: Speed: the machine: heat heavy (2 of 4); of its 8 cores the game kept 2.4 busy\n'
    + '[2026.12.27-09.00.30:000][500]LogTheater: Display: Speed: the rules took 20000.0 ms over endMonth\n[2026.12.27-09.00.31:000][550]LogTheater: Display: Speed: the rules took 400.0 ms over endMonth\n';

  it.skipIf(!python)('says how much of the wait the helper worked, on which kind of core and at what pace, and what the game kept', () => {
    // from 10 s to 30 s the helper has a whole core: a quarter of it a quick one at 3.0 GHz, the rest a thrifty one at 2.0; the game two and a half cores, all quick
    const rows: string[] = [];
    for (let s = 0; s <= 40; s += 0.5) {
      const w = Math.min(20, Math.max(0, s - 10)), g = 2.5 * s;
      rows.push(`${(t0 + s).toFixed(2)}\tgame\t70\twork=${g};steps=${g * 4};beats=${g * 3};ready=0;quick=${g};qsteps=${g * 4};qbeats=${g * 3}`,
        `${(t0 + s).toFixed(2)}\trules\t71\twork=${w};steps=${w * 5};beats=${w * 0.25 * 3 + w * 0.75 * 2};ready=${w * 0.1};quick=${w * 0.25};qsteps=${w * 2};qbeats=${w * 0.25 * 3}`);
    }
    const out = read(rows, log);
    expect(out.match(/a month of/g)?.length).toBe(1); // (the short one is no wait)
    expect(out).toContain("a month of 20.0 s, the Mac's heat heavy");
    expect(out).toMatch(/the rules helper +at work 100 % of the time, +25 % of it on the quick cores at 3\.0 GHz, the thrifty ones at 2\.0 GHz, 5\.0 billion steps a second; ready without a core 2\.0 s/);
    expect(out).toMatch(/the game +at work 250 % of the time, 100 % of it on the quick cores at 3\.0 GHz, 4\.0 billion steps a second/);
  });

  it.skipIf(!python)('says so where the Mac does not tell its cores apart, or the watch came late', () => {
    const rows = [0, 40].map((s) => `${(t0 + s).toFixed(2)}\trules\t71\twork=${s};steps=${s * 5};beats=${s * 2};ready=0`);
    const out = read(rows, log);
    expect(out).toContain('2.0 GHz on average (this Mac does not tell the two kinds of core apart)');
    expect(out).toMatch(/the game +not watched through all of it/);
  });

  it('finds the helper by the line the game writes, rides beside the flight and is stopped with it', () => {
    expect(host).toContain('compiled as they run (helper process %d)');
    expect(readFileSync(`${tools}/whichcores.py`, 'utf8')).toContain('JavaScript shell, compiled as they run \\(helper process (\\d+)\\)');
    expect(speed).toContain('Speed: the machine: heat %s');
    expect(night).toContain('python3 -I "$k" watch "$D/logs/$n.log" "$O/months/$n.cores.tsv" 900 $$ & kp=$!;');
    expect(night).toContain('[ -n "$kp" ] && { kill "$kp" 2>/dev/null; wait "$kp" 2>/dev/null; }');
    expect(months).toContain("os.path.join(os.path.dirname(HERE), 'whichcores.py')");
  });
});

describe('the pieces of the night', () => {
  it('are flown by name only, behind the folder they need, and leave nothing of size', () => {
    const list: string = /^\[ \$# -gt 0 \] \|\| set -- (.*)$/m.exec(night)![1];
    for (const piece of ['speed-monthwait', 'speed-monthwait-calm', 'speed-months-jsc']) {
      expect(night).toContain(`  ${piece}) if [ -e "$MONTHS/`);
      expect(list.split(' ')).not.toContain(piece);
      expect(night).toMatch(new RegExp(`^#   ${piece} +\\d min  BY NAME ONLY`, 'm'));
    }
    expect(night).toContain('take "-TheaterSteps=$O/months/month-wait.steps.txt" -TheaterScreenSize=medium -TheaterR2RowsAsShipped -TheaterWorld -TheaterFar');
    expect(night).toContain('rm -f "$O/months/sui-1944-03-late-war.json" "$O/months/ger-1943-09-late-war.json"');
  });

  it('flies the same two wars once more with the countries counted, by name only, where the game and its rules can', () => {
    expect(night).toContain('monthwait "$n" -TheaterWorldMoves');
    expect(night).toMatch(/speed-worldmoves\) if ! has "tc\.UI\.WorldMoves" Campaign\/CampaignPlayerController\.cpp;/);
    expect(night).toMatch(/^#   speed-worldmoves +\d min  BY NAME ONLY/m);
    const list: string = /^\[ \$# -gt 0 \] \|\| set -- (.*)$/m.exec(night)![1];
    expect(list.split(' ')).not.toContain('speed-worldmoves');
  });

  it('flies them once more drawn at 30 frames a second, set for that launch alone', () => {
    expect(night).toContain('monthwait "$n" -TheaterSet=t.MaxFPS=30;');
  });

  it('two wars, two months each, two presses a month (the first may only show the nudge) and the card put away', () => {
    const played: string[] = steps.split('\n').filter((line: string) => line && !line.startsWith('#')).map((line: string) => line.split('\t').filter(Boolean).join(' '));
    const month = ['end-month', 'end-month', 'close'];
    expect(played).toEqual(['load sui-1944-03-late-war.json does', ...month, ...month, 'load ger-1943-09-late-war.json does', ...month, ...month]);
    for (const war of ['sui-1944-03-late-war', 'ger-1943-09-late-war']) expect(existsSync(resolve(`${tools}/month_wait/${war}.json.gz`))).toBe(true);
  });

  it('the change is a small list of replacements over one named version of the rules', () => {
    const change = JSON.parse(readFileSync(`${tools}/month_wait/shorter-wait.patch.json`, 'utf8')) as { commit: string; replacements: [number, number, string[]][] };
    expect(change.commit).toMatch(/^[0-9a-f]{40}$/);
    let last = -1;
    for (const [before, gone, come] of change.replacements) {
      expect(before).toBeGreaterThanOrEqual(last);
      expect(come.length + gone).toBeGreaterThan(0);
      last = before + gone;
    }
  });
});
