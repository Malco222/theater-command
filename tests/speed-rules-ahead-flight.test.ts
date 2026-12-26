// What beginning the rules before the campaign table gives a launch (the thread "Make the whole game faster", 25
// December 2026: tc.Speed.RulesAhead, 0 as it comes, read as the launch has it). The rules' helper is started before
// the table is built and reads its 14 MB book beside it; all that can give is the game thread's wait between two lines
// of the log, "Campaign table built" and "Bringing up level for play took", 0.215 to 0.273 s in the MacBook Air's 46
// full logs of 23 December. night-speed.sh's piece speed-rulesahead flies speed-groundahead's short sitting six times,
// as built and with the switch, and rulesspan.py reads the wait from the logs' stamps.
// Held here: the piece flies by name only and only in a game that has the switch; its launches change none of the
// four tc.UI variables whose change throws the head start away; a launch with the switch is watched, and one whose
// level has not come up 60 s after its table stood is stopped, after which no further launch flies with it; the
// reader counts a launch by what its log says (taken, thrown away, idle, never up), tells a gain put into made-up
// launches, calls none where the table grew slower by as much, and says NO READING without a launch each way.
// @ts-ignore (node's own modules: the test reads the night's script from the tree and runs the reader)
import { spawnSync } from 'node:child_process';
// @ts-ignore
import { existsSync, mkdirSync, mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

const tools = 'unreal/TheaterCommand/Tools/speed_night';
const night: string = readFileSync(`${tools}/night-speed.sh`, 'utf8');
const fn = night.slice(night.indexOf('rulescap() {'), night.indexOf("\n# what the far shell holes' bare level saves the chip late in a fight"));
const piece = night.slice(night.indexOf('  speed-rulesahead) if'), night.indexOf('  speed-farholes-pro|'));

const stamp = (ms: number): string => {
  const s = Math.floor(ms / 1000);
  const two = (n: number): string => String(n).padStart(2, '0');
  return `[2026.12.27-${two(Math.floor(s / 3600) % 24)}.${two(Math.floor(s / 60) % 60)}.${two(s % 60)}:${String(ms % 1000).padStart(3, '0')}][  0]`;
};

type How = 'as built' | 'taken' | 'thrown' | 'stuck';
// A launch's lines as the Mac writes them (the order and the texts of camp-highmap.log of 23 December).
function launch(how: How, table: number, wait: number, left = 0): string {
  const up = 66_645_390; // (18:30:45.390)
  const stood = up + 51 + Math.round(table * 1000);
  const helper = "LogTheater: Display: Rules: running in the Mac's own JavaScript shell, compiled as they run (helper process 65217)";
  const lines = [`${stamp(up)}LogWorld: Bringing World /Game/Campaign/Maps/CampaignMap.CampaignMap up for play (max tick rate 0) at 2026.12.27-13.30.45`];
  if (how !== 'as built') {
    lines.push(`${stamp(up + 20)}${helper}`);
    lines.push(`${stamp(up + 29)}LogTheater: Display: Rules ahead: the rules are begun before the table is built and not waited for (tc.Speed.RulesAhead): lines told 3; starting their helper and telling them took 9 ms`);
  }
  lines.push(`${stamp(up + 51)}LogTheater: Campaign data: 915 regions, 52 nations, 171 corps, 67 seas, 551 landmasses`);
  lines.push(`${stamp(stood)}LogTheater: Campaign table built in ${table.toFixed(2)} s: 0 labels, 0 army pieces`);
  if (how === 'stuck') return `${lines.join('\n')}\n`;
  if (how === 'as built') lines.push(`${stamp(stood + 9)}${helper}`);
  if (how === 'taken') lines.push(`${stamp(stood + 2)}LogTheater: Display: Rules ahead: taken ${(table + 0.05).toFixed(2)} s after they were begun; what was told then was told again letter for letter (lines 3), and ${left} ms were left to wait for the answers`);
  if (how === 'thrown') {
    lines.push(`${stamp(stood + 2)}LogTheater: Display: Rules ahead: what was begun before the table is not used (line 2 was told otherwise the second time). The rules are begun again from nothing, as before.`);
    lines.push(`${stamp(stood + 12)}${helper}`);
  }
  lines.push(`${stamp(stood + Math.round(wait * 1000))}LogWorld: Bringing up level for play took: ${(0.051 + table + wait).toFixed(6)}`);
  lines.push(`${stamp(stood + Math.round(wait * 1000) + 900)}LogInit: Display: Engine is initialized. Leaving FEngineLoop::Init()`);
  return `${lines.join('\n')}\n`;
}

function reads(flights: Array<[string, string, string]>): string {
  const folder = mkdtempSync(join(tmpdir(), 'rules-ahead-'));
  for (const [name, , text] of flights) writeFileSync(join(folder, `${name}.log`), text);
  const ran = spawnSync('python3', ['-I', `${tools}/rulesspan.py`, folder, ...flights.map(([name, asked]) => `${name}=${asked}`)], { encoding: 'utf8' });
  expect(ran.status, ran.stderr).toBe(0);
  return ran.stdout;
}

const ON = 'tc.Speed.RulesAhead=1';

describe('the rules begun before the campaign table, priced by the wait after it (speed-rulesahead)', () => {
  it('flies by name only, six launches, and only in a game that has the switch', () => {
    const list = night.match(/^\[ \$# -gt 0 \] \|\| set -- (.+)$/m);
    expect(list).not.toBeNull();
    expect(list![1]).not.toContain('speed-rulesahead');
    expect(night).toMatch(/^#   speed-rulesahead  6 min  BY NAME ONLY/m);
    expect(piece).toContain('speed-rulesahead) if ! has "tc.Speed.RulesAhead" Campaign/CampaignSession.cpp; then out "$n"');
    expect(piece).toContain('elif [ ! -e "$AHEAD/ground-ahead.steps.txt" ]; then out "$n"');
    expect(piece).toContain('else once "$NOW$n" rulesahead "$n"; fi;;');
    expect(fn.length).toBeGreaterThan(1500);
    // (as built first and last, and each side once after the other: neither has only the launches that came first)
    expect(fn).toContain('for way in - R - R R -; do');
    expect(fn.match(/\bfly /g)).toHaveLength(1);
    // (speed-groundahead's sitting and words, so the two pieces' launches are of one kind)
    const mine = fn.match(/rulesahead_once\(\) \{[^\n]*\n\s+fly "\$D\/tool\/timed\.sh" "\$n" 150 take (.*?); c=\$\?/)![1];
    const theirs = night.match(/groundahead_once\(\) \{[^\n]*\n\s+fly "\$D\/tool\/timed\.sh" "\$n" 150 take (.*?); c=\$\?/)![1];
    expect(mine.replace('rulesahead/', 'groundahead/')).toBe(theirs);
    expect(readFileSync(`${tools}/ground_ahead/ground-ahead.steps.txt`, 'utf8')).toMatch(/^start\tGER 1939-09 seed 1\tdoes$/m);
    // (the switch is read as the launch has it: one -TheaterSet word, and nothing else set by the piece)
    expect(fn).toContain('rulesahead_once "$n-$i" -TheaterSet=tc.Speed.RulesAhead=1; r=$?; told+=("$n-$i=tc.Speed.RulesAhead=1")');
    expect(fn.match(/-TheaterSet=/g)).toHaveLength(1);
    // (a launch that changes one of these four by -TheaterSet= throws the head start away: none is a word of the piece)
    for (const name of ['tc.UI.HomeFront', 'tc.UI.BuildDoor', 'tc.UI.HoldOrder', 'tc.UI.WorldMoves', '-TheaterWorldMoves']) {
      expect(fn.split('\n').filter((line: string) => !line.startsWith('#')).join('\n'), name).not.toContain(name);
    }
    // (what every launch's set word is given beside it is no tc.UI variable either)
    expect(night).toMatch(/^KEEP=""; .* \|\| KEEP="tc\.Speed\.TidyAside=0"$/m);
    // (a launch that told nothing, or did not come up, is not marked as flown)
    expect(fn).toContain('case "$r" in *"NO READING"*|*"DID NOT COME UP"*)');
    // (the Mac's bash is 3.2: a case inside $( ) does not parse there)
    expect(fn).not.toMatch(/\$\([^)]*\bcase\b/);
    expect(readFileSync(`${tools}/rulesspan.py`, 'utf8').length).toBeGreaterThan(3000);
  });

  it('watches a launch with the switch and stops it 60 s after its table stood without the level', () => {
    expect(fn).toContain('case " ${*:2} " in *tc.Speed.RulesAhead=1*) rulescap "$n" & wp=$!;; esac');
    expect(fn).toContain('[ -n "$wp" ] && { kill "$wp" 2>/dev/null; wait "$wp" 2>/dev/null; }');
    expect(fn).toContain('while [ $k -lt ${RULESCAP:-60} ] && [ -e "$D/logs/$n.log" ] && ! grep -a -q "Bringing up level for play" "$D/logs/$n.log" 2>/dev/null; do sleep 1; k=$((k + 1)); done');
    expect(fn).toContain('touch "$W/$n.stop"');
    // (no further launch with it after one that did not come up)
    expect(fn).toContain('elif [ -n "$bad" ]; then echo "    $n-$i: left out: no further launch with tc.Speed.RulesAhead after the one that did not come up"; continue');
    expect(fn).toContain('THE SWITCH STAYS 0, and the whole-game thread is to be told');
    // The watch itself, with a limit of one second: the engine's earlier line "Bringing World ... up for play" stands
    // before the table and must not count as the level; a level that comes in time is left alone.
    const cap = fn.slice(0, fn.indexOf('\nrulesahead_once() {'));
    const room = mkdtempSync(join(tmpdir(), 'rules-cap-'));
    mkdirSync(join(room, 'logs'));
    mkdirSync(join(room, 'w'));
    writeFileSync(join(room, 'cap.sh'), `${cap}\n`);
    writeFileSync(join(room, 'logs', 'a.log'), 'LogWorld: Bringing World /Game/Campaign/Maps/CampaignMap up for play (max tick rate 0)\nLogTheater: Campaign table built in 2.97 s\n');
    writeFileSync(join(room, 'logs', 'b.log'), 'LogTheater: Campaign table built in 2.97 s\nLogWorld: Bringing up level for play took: 3.19\n');
    writeFileSync(join(room, 'logs', 'c.log'), 'LogWorld: Bringing World /Game/Campaign/Maps/CampaignMap up for play (max tick rate 0)\n');
    const ran = spawnSync('bash', ['-c', `D="${room}"; W="${room}/w"; RULESCAP=1; . "${room}/cap.sh"; for n in a b c; do rulescap $n & done; sleep 3; kill $(jobs -p) 2>/dev/null; wait 2>/dev/null; ls "${room}/w"`], { encoding: 'utf8' });
    expect(ran.stdout).toContain('a: NO "Bringing up level for play" 1 s AFTER "Campaign table built": STOPPED');
    expect(ran.stdout.trim().split('\n').pop()).toBe('a.stop');
  }, 20_000);

  it('tells a gain that was put into made-up launches, by the wait and by what the logs say', () => {
    const said = reads([
      ['f-1', 'as built', launch('as built', 2.69, 0.25)],
      ['f-2', ON, launch('taken', 2.89, 0.02)],
      ['f-3', 'as built', launch('as built', 2.95, 0.237)],
      ['f-4', ON, launch('taken', 2.96, 0.02)],
      ['f-5', ON, launch('taken', 2.91, 0.055, 35)],
      ['f-6', 'as built', launch('as built', 2.94, 0.247)],
    ]);
    expect(said).toContain('    f-1 (as built): wait 0.250, the table 2.69, the level\'s bring-up 2.99; the helper after it.');
    expect(said).toContain('    f-2 (tc.Speed.RulesAhead=1): wait 0.020, the table 2.89, the level\'s bring-up 2.96; begun: 3 lines told in 9 ms; taken 2.94 s after, 3 lines told again, 0 ms left to wait; the helper before the table.');
    expect(said).toContain('== SO, the wait: 0.24 to 0.25 s without it (3 launches), 0.02 to 0.06 s with it (3): 0.23 s SHORTER');
    expect(said).toContain('the book was not read when the table stood in 1 of 3 launches with it: 35 ms left to wait at the most');
    expect(said).toContain('no slower table to be seen');
    expect(said.trim().split('\n').pop()).toBe('== A GAIN OF 0.23 s A START');
  });

  it('calls no gain where the table grew slower by as much, and none where the waits lie together', () => {
    const slow = reads([
      ['f-1', 'as built', launch('as built', 2.69, 0.25)],
      ['f-2', ON, launch('taken', 3.29, 0.02)],
      ['f-3', 'as built', launch('as built', 2.95, 0.237)],
      ['f-4', ON, launch('taken', 3.36, 0.02)],
    ]);
    expect(slow).toContain('0.22 s SHORTER');
    expect(slow).toContain('THE TABLE IS BUILT 0.50 s MORE SLOWLY WITH THE HELPER READING BESIDE IT');
    expect(slow.trim().split('\n').pop()).toBe('== NO GAIN: the wait is 0.22 s shorter and the table 0.50 s slower');
    // (a table a little slower in every launch: the gain is said less what it costs)
    const part = reads([
      ['f-1', 'as built', launch('as built', 2.80, 0.25)],
      ['f-2', ON, launch('taken', 2.96, 0.02)],
      ['f-3', 'as built', launch('as built', 2.82, 0.246)],
      ['f-4', ON, launch('taken', 2.98, 0.02)],
    ]);
    expect(part.trim().split('\n').pop()).toBe("== A GAIN OF 0.07 s A START: the wait's 0.23 less the table's 0.16");
    const same = reads([
      ['f-1', 'as built', launch('as built', 2.9, 0.25)],
      ['f-2', ON, launch('taken', 2.9, 0.19)],
      ['f-3', 'as built', launch('as built', 2.9, 0.22)],
    ]);
    expect(same).toContain('NOT TO BE TOLD APART');
    expect(same.trim().split('\n').pop()).toBe('== NOT TO BE TOLD');
    const worse = reads([
      ['f-1', 'as built', launch('as built', 2.9, 0.25)],
      ['f-2', ON, launch('taken', 2.9, 0.6, 580)],
    ]);
    expect(worse.trim().split('\n').pop()).toBe('== A LOSS OF 0.35 s A START');
  });

  it('counts a launch by what its log says, and says NO READING without a launch each way', () => {
    const said = reads([
      ['f-1', 'as built', launch('as built', 2.69, 0.25)],
      ['f-2', `${ON},tc.UI.HomeFront=0`, launch('thrown', 2.89, 0.236)],
      ['f-3', ON, launch('stuck', 2.9, 0)],
      ['f-4', ON, launch('as built', 2.95, 0.237)],
    ]);
    expect(said).toContain('f-2 (tc.Speed.RulesAhead=1,tc.UI.HomeFront=0): wait 0.236');
    expect(said).toContain('the helper before the table, 2 helpers started. THE HEAD START WAS THROWN AWAY (line 2 was told otherwise the second time)');
    expect(said).toContain('f-3 (tc.Speed.RulesAhead=1): no wait to read; begun: 3 lines told in 9 ms; the helper before the table. DID NOT COME UP: no "Bringing up level for play" after "Campaign table built", with the rules begun ahead');
    expect(said).toContain('f-4 (tc.Speed.RulesAhead=1): wait 0.237, the table 2.95, the level\'s bring-up 3.24; the helper after it. THE SWITCH DID NOT ACT (asked for, and nothing was begun)');
    expect(said).toContain('== 1 LAUNCH DID NOT COME UP WITH THE RULES BEGUN AHEAD (f-3): the fault the whole-game thread asked to be told of. THE SWITCH STAYS 0');
    expect(said).toContain('== 1 launch threw the head start away and began the rules again as before (f-2): no price of the switch; a launch word that changes tc.UI.HomeFront, BuildDoor, HoldOrder or WorldMoves always ends so');
    expect(said.trim().split('\n').pop()).toBe('== NO READING: 0 launches with the head start taken and 1 without it; one each is the least');
    // (the engine's earlier line is not the level's: a launch with it alone has no wait)
    const early = reads([['f-1', 'as built', launch('stuck', 2.9, 0).replace(/^.*Rules.*\n/gm, '')]]);
    expect(early).toContain('f-1 (as built): no wait to read');
    expect(early).toContain('no "Bringing up level for play" after "Campaign table built" in its log');
  });

  it('reads the game\'s own lines, where the tree has the switch', () => {
    const source = 'unreal/TheaterCommand/Source/TheaterCommand/Campaign/CampaignSession.cpp';
    const game: string = existsSync(source) ? readFileSync(source, 'utf8') : '';
    // (the whole-game thread's branch is not in this tree until the update's manager joins it: then these hold the
    // reader to the game's words)
    if (!game.includes('tc.Speed.RulesAhead')) return;
    for (const words of [
      'Rules ahead: the rules are begun before the table is built and not waited for (tc.Speed.RulesAhead): lines told %d; starting their helper and telling them took %.0f ms',
      'Rules ahead: taken %.2f s after they were begun; what was told then was told again letter for letter (lines %d), and %.0f ms were left to wait for the answers',
      'Rules ahead: what was begun before the table is not used (%s). The rules are begun again from nothing, as before.',
      'Rules ahead: nothing is begun before the table (%s). The rules are begun once it stands, as before.',
    ]) expect(game, words).toContain(words);
    expect(readFileSync('unreal/TheaterCommand/Source/TheaterCommand/Rules/RulesHost.cpp', 'utf8')).toContain("Rules: running in the Mac's own JavaScript shell");
  });
});
