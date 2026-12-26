// The stand-alone trial (waste, 25 December 2026). Every Mac build of the 3D game so far runs inside Unreal's editor
// program (the Play icon's "UnrealEditor ... -game"). unreal/TheaterCommand/Tools/standalone is a kit to try the game
// as a program of its own on the MacBook Air, beside the Play icon's game: reaches.py finds every file and asset the
// code reaches for, package.sh compiles, cooks and stages, carry.py lays the loose files into the app, run.sh starts
// it with a copy of the player's saved wars at most, standread.py reads launches flown both ways.
//
// The kit's own check (check.sh: a made-up game and a stand-in for Unreal's tools) runs here, and a few things the
// trial stands on are pinned: the Play icon is not touched, the game's target keeps its build small, the two shell
// scripts stay within what the Mac's old bash reads, and every data file the game asks the repository for is there.
// A reach the kit does not yet know (a new use of the project's folder, a new module loaded by name) does NOT turn
// this red: package.sh refuses to pack past it, and that is early enough for a trial.
// @ts-ignore (node's own module: the test runs the kit's tools)
import { spawnSync } from 'node:child_process';
// @ts-ignore (node's own module: the test reads the 3D game's files from the tree)
import { existsSync, readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const game = 'unreal/TheaterCommand';
const kit = `${game}/Tools/standalone`;
const python = spawnSync('python3', ['--version']).status === 0;
const run = (words: string[]): { code: number | null; out: string } => {
  const done = spawnSync(words[0], words.slice(1), { encoding: 'utf8' });
  return { code: done.status, out: `${done.stdout}${done.stderr}` };
};

describe('the stand-alone trial kit', () => {
  it('is whole', () => {
    for (const name of ['README.md', 'reaches.py', 'package.sh', 'carry.py', 'run.sh', 'standread.py', 'packread.py', 'selfcheck.py', 'check.sh']) {
      expect(existsSync(`${kit}/${name}`), name).toBe(true);
    }
  });

  it.skipIf(!python)('passes its own check against a made-up game and a stand-in for Unreal\'s tools', () => {
    const done = run(['/bin/bash', `${kit}/check.sh`]);
    expect(done.out, done.out.slice(-3000)).toContain('standalone: PASS');
    expect(done.out).toMatch(/selfcheck: \d\d+ checks, 0 failed/);
    expect(done.code).toBe(0);
  }, 120_000);

  it.skipIf(!python)('reads the game\'s own sources, and every file the game asks the repository for is there', () => {
    const done = run(['python3', '-I', `${kit}/reaches.py`]);
    expect(done.code, done.out.slice(-2000)).toBe(0);
    expect(done.out).toMatch(/reaches\.py: \d\d\d+ source files read/);
    // (faults of the game itself, whichever program runs it)
    expect(done.out, 'ResolveDataFile asks for a file that is not in src/generated or data/campaign').not.toContain('NOT IN THE REPOSITORY');
    expect(done.out, 'the game reads a file beside Content that is not in the project').not.toContain('NOT IN THE PROJECT');
    expect(done.out, 'two data files of one name would land in one folder').not.toContain('TWO FILES OF ONE NAME');
    // (what the cook is told by name: the list package.sh hands on)
    const assets = run(['python3', '-I', `${kit}/reaches.py`, '--engine-assets']);
    expect(assets.code).toBe(0);
    for (const line of assets.out.trim().split('\n')) expect(line, 'an engine asset by its package name').toMatch(/^\/Engine\/[\w/]+$/);
  }, 60_000);

  it('never touches the Play icon, and the Play icon knows nothing of it', () => {
    const play = readFileSync('unreal/Play Theater Command.command', 'utf8');
    expect(play).not.toMatch(/standalone/i);
    expect(play).toContain('UnrealEditor.app/Contents/MacOS/UnrealEditor');
    for (const name of ['package.sh', 'run.sh', 'carry.py']) {
      const text = readFileSync(`${kit}/${name}`, 'utf8');
      expect(text, name).not.toContain('Play Theater Command.command');
      // (the settings the editor's program keeps for the player are read for a copy at most, never written)
      expect(text.match(/>\s*"?\$PROJECT_DIR\/Saved\/(?:Campaign|Config)/g), name).toBeNull();
    }
    // the only thing ever taken away under the project is the cook the kit itself made, by its own mark
    const pack = readFileSync(`${kit}/package.sh`, 'utf8');
    const removes = [...pack.matchAll(/^\s*rm -rf (.*)$/gm)].map((m) => m[1].trim());
    expect(removes).toEqual(['"${OUT:?}"', '"${PROJECT_DIR:?}/Saved/Cooked"']);
    expect(pack).toMatch(/if \[ -f "\$OUT\/standalone-kit\.txt" \]; then\n[^\n]*\n\s*rm -rf "\$\{OUT:\?\}"/);
    expect(pack).toMatch(/if \[ -f "\$PROJECT_DIR\/Saved\/Cooked\/standalone-kit\.txt" \]; then\n[^\n]*\n\s*rm -rf "\$\{PROJECT_DIR:\?\}\/Saved\/Cooked"/);
    expect(readFileSync(`${kit}/run.sh`, 'utf8')).not.toMatch(/\brm\b/);
  });

  it('the two shell scripts stay within what the Mac\'s bash 3.2 reads', () => {
    for (const name of ['package.sh', 'run.sh', 'check.sh']) {
      const text = readFileSync(`${kit}/${name}`, 'utf8');
      expect(text.startsWith('#!/bin/bash\n'), name).toBe(true);
      for (const [what, pattern] of [
        ['a table by names (declare -A)', /declare -A|local -A/],
        ['mapfile or readarray', /\b(mapfile|readarray)\b/],
        ['${x,,} or ${x^^}', /\$\{\w+(,,|\^\^)/],
        ['|& or &>>', /\|&|&>>/],
        ['a case inside $( ), whose ")" the old bash takes for the end', /\$\([^()]*\bcase\b/],
        ['[[ =~ ]]', /=~/],
      ] as [string, RegExp][]) {
        expect(pattern.test(text), `${name}: ${what}`).toBe(false);
      }
    }
  });

  it('the game\'s target leaves the debugging notes out, as the editor\'s does, and is otherwise the plain game target', () => {
    const own = readFileSync(`${game}/Source/TheaterCommand.Target.cs`, 'utf8');
    const editor = readFileSync(`${game}/Source/TheaterCommandEditor.Target.cs`, 'utf8');
    expect(own).toContain('Type = TargetType.Game;');
    expect(own).toContain('DebugInfo = DebugInfoMode.None;');
    expect(editor).toContain('Type = TargetType.Editor;');
    expect(editor).toContain('DebugInfo = DebugInfoMode.None;');
    // (a stand-alone game links no editor module: the day Build.cs names one, the game target no longer builds)
    const rules = readFileSync(`${game}/Source/TheaterCommand/TheaterCommand.Build.cs`, 'utf8').split('\n').filter((l: string) => !l.trim().startsWith('//')).join('\n');
    expect(rules).not.toMatch(/"(UnrealEd|EditorSubsystem|EditorFramework|AssetTools|LevelEditor|Kismet|PropertyEditor|EditorScriptingUtilities|ToolMenus)"/);
  });
});
