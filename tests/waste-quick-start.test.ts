// The quick start (waste, 25 December 2026). Before Unreal is started at all, the Play icon asks the build tool
// whether the game's code is built, bundles the rules again and works out what the music and the sound effects were
// made from: four to five seconds on the MacBook Air to learn, on nearly every start, that nothing has changed.
// unreal/TheaterCommand/Tools/quick_start keeps a note of what those four last ran on and can say in a fraction of a
// second whether it still holds (fresh.sh); play.patch is the Play icon's change, NOT laid on: the icon changes only
// with Brian's yes.
//
// The kit's own check (check.sh: a made-up game in a checkout of its own) runs here, and what the trial stands on is
// pinned: the Play icon is as it was, the patch still lies on it and leaves sound bash, everything the four checks
// are made from is among the folders the note covers, and the timer bundles the rules with build_rules.sh's words.
// @ts-ignore (node's own module: the test runs the kit's tools)
import { spawnSync } from 'node:child_process';
// @ts-ignore (node's own module: the test reads the 3D game's files from the tree)
import { existsSync, mkdtempSync, mkdirSync, copyFileSync, readFileSync, rmSync } from 'node:fs';
// @ts-ignore (node's own module)
import { tmpdir } from 'node:os';
// @ts-ignore (node's own module)
import { join, resolve } from 'node:path';
import { describe, expect, it } from 'vitest';

const game = 'unreal/TheaterCommand';
const kit = `${game}/Tools/quick_start`;
const play = 'unreal/Play Theater Command.command';
const run = (words: string[], cwd?: string): { code: number | null; out: string } => {
  const done = spawnSync(words[0], words.slice(1), { encoding: 'utf8', cwd });
  return { code: done.status, out: `${done.stdout}${done.stderr}` };
};
const git = run(['git', '--version']).code === 0;
// (a checkout, not an unpacked archive: the kit's check commits in a checkout of its own, and the patch is laid by git)
const checkout = git && run(['git', 'rev-parse', '--is-inside-work-tree']).out.trim() === 'true';

describe('the quick start kit', () => {
  it('is whole', () => {
    for (const name of ['README.md', 'fresh.sh', 'time.sh', 'play.patch', 'check.sh']) {
      expect(existsSync(`${kit}/${name}`), name).toBe(true);
    }
  });

  it.skipIf(!checkout)('passes its own check on a made-up game, the real Play icon with the patch laid on included', () => {
    const done = run(['/bin/bash', `${kit}/check.sh`]);
    expect(done.out, done.out.slice(-3000)).toMatch(/quick_start: PASS \(\d\d+ checks\)/);
    expect(done.code).toBe(0);
  }, 240_000);

  it('leaves the Play icon as it was: the four checks, every start', () => {
    const text = readFileSync(play, 'utf8');
    expect(text).not.toMatch(/quick_start|fresh\.sh/);
    expect(text).toContain('if ! ./Tools/build.sh > /tmp/theater-command-build.log 2>&1; then');
    expect(text).toContain('./Tools/build_rules.sh > /tmp/theater-command-rules.log 2>&1 || true');
    expect(text).toContain('PIECE="$(./Tools/build_music.sh --stamp 2> /dev/null)"');
    expect(text).toContain('EFFECTS="$(./Tools/build_sounds.sh --stamp 2> /dev/null)"');
  });

  it.skipIf(!git)('has a patch that lies on the Play icon and leaves sound bash, with the four checks between its two lines', () => {
    const lay = mkdtempSync(join(tmpdir(), 'tc-quick-patch-'));
    try {
      mkdirSync(join(lay, 'unreal'));
      copyFileSync(play, join(lay, play));
      const laid = run(['git', 'apply', resolve(`${kit}/play.patch`)], lay);
      expect(laid.code, laid.out).toBe(0);
      const text: string = readFileSync(join(lay, play), 'utf8');
      expect(run(['/bin/bash', '-n', join(lay, play)]).code).toBe(0);
      const asked = text.indexOf('if ./Tools/quick_start/fresh.sh check > /tmp/theater-command-fresh.log 2>&1; then');
      const noted = text.indexOf('./Tools/quick_start/fresh.sh mark "$PIECE" "$EFFECTS"');
      const starts = text.indexOf('echo "Starting Theater Command..."');
      expect(asked).toBeGreaterThan(0);
      expect(noted).toBeGreaterThan(asked);
      expect(starts).toBeGreaterThan(noted);
      for (const step of ['./Tools/build.sh >', './Tools/build_rules.sh >', './Tools/build_music.sh --stamp', './Tools/build_sounds.sh --stamp']) {
        const at = text.indexOf(step);
        expect(at, step).toBeGreaterThan(asked);
        expect(at, step).toBeLessThan(noted);
      }
      // (the game is started the same way, by the same words)
      const line = (all: string): string => all.split('\n').find((one) => one.includes('UnrealEditor.app/Contents/MacOS/UnrealEditor')) ?? '';
      expect(line(text)).toBe(line(readFileSync(play, 'utf8')));
      // (the patch adds and takes away nothing but its own lines: one line of the icon is reworded, for the bundle's ending)
      const gone = readFileSync(`${kit}/play.patch`, 'utf8').split('\n').filter((one: string) => one.startsWith('-') && !one.startsWith('---'));
      expect(gone).toEqual(['-./Tools/build_rules.sh > /tmp/theater-command-rules.log 2>&1 || true']);
    } finally {
      rmSync(lay, { recursive: true, force: true });
    }
  });

  it('covers everything the four checks are made from', () => {
    const fresh: string = readFileSync(`${kit}/fresh.sh`, 'utf8');
    for (const folder of ['"$pre/Source"', '"$pre/TheaterCommand.uproject"', '"$pre/Rules"', '"$pre/Tools"', '"$pre/Sounds"', '"$pre/Music"', '"src"', '"data"', '"package-lock.json"', 'Play Theater Command.command']) {
      expect(fresh, folder).toContain(folder);
    }
    // The rules' bundle: its doorway is in Rules, and build_rules.sh names src and data as what it is made from.
    const rules: string = readFileSync(`${game}/Tools/build_rules.sh`, 'utf8');
    expect(rules).toContain('"$PROJECT/Rules/campaign-bridge.ts"');
    expect(rules).toContain('-- src data');
    // The doorway's own files reach into src and into their own folder, and nowhere else.
    for (const name of ['campaign-bridge.ts', 'battle-bridge.ts']) {
      const text: string = readFileSync(`${game}/Rules/${name}`, 'utf8');
      const imports = [...text.matchAll(/^(?:import\b.*|\}.*)\bfrom\s+'([^']+)';/gm)];
      expect(imports.length, name).toBeGreaterThan(3);
      for (const from of imports) {
        expect(from[1], `${name} imports ${from[1]}`).toMatch(/^(\.\/|\.\.\/\.\.\/\.\.\/(src|data)\/)/);
      }
    }
    // The music's stamp: the scripts in Tools and the score's recordings; the sounds': its script and the recordings.
    const music: string = readFileSync(`${game}/Tools/build_music.sh`, 'utf8');
    expect(music).toContain('cat "$HERE"/make_music*.mjs; for F in "$PROJECT"/Music/Score/*.wav');
    const sounds: string = readFileSync(`${game}/Tools/build_sounds.sh`, 'utf8');
    expect(sounds).toContain('cat "$HERE/make_sounds.mjs"; cat "$PROJECT"/Sounds/Real/*.wav 2> /dev/null || true; cat "$PROJECT"/Sounds/Radio/*.wav');
    // The build: the game's target by its project file. (A plugin of the project's own would be in Plugins, which the note covers.)
    const build: string = readFileSync(`${game}/Tools/build.sh`, 'utf8');
    expect(build).toContain('TheaterCommandEditor Mac Development -project="$PROJECT_DIR/TheaterCommand.uproject"');
    // And the same reading of the build tool's record as build.sh has.
    for (const words of [`sed -n 's/.*"TheaterCommand": "\\(.*\\)".*/\\1/p'`, 'libUnrealEditor-TheaterCommand*.dylib']) {
      expect(build, words).toContain(words);
      expect(fresh, words).toContain(words);
    }
  });

  it('times the rules\' bundle with the words build_rules.sh has', () => {
    // (since 26 December 2026 the bundler is Tools/american/build.mjs: its own line, and the bundle's first line under it)
    const words = (text: string): string[] => text.split('\n').map((one) => one.trim()).filter((one) => one.startsWith('node "') || one.startsWith('"// The campaign rules,'));
    const rules = words(readFileSync(`${game}/Tools/build_rules.sh`, 'utf8'));
    const timer = words(readFileSync(`${kit}/time.sh`, 'utf8'));
    expect(rules.length).toBe(2);
    expect(rules[0]).toBe('node "$HERE/american/build.mjs" "$PROJECT/Rules/campaign-bridge.ts" "$OUT" \\');
    expect(timer.map((one) => one.replace('$stamp', '$STAMP').replace('$PROJECT/Tools/', '$HERE/').replace('$TMP/campaign-rules.js', '$OUT'))).toEqual(rules);
  });

  it('keeps within what the Mac\'s old bash reads, and writes one file', () => {
    for (const name of ['fresh.sh', 'time.sh', 'check.sh']) {
      const text: string = readFileSync(`${kit}/${name}`, 'utf8');
      expect(run(['/bin/bash', '-n', `${kit}/${name}`]).code, name).toBe(0);
      expect(text.startsWith('#!/bin/bash\n'), name).toBe(true);
      // (bash 3.2: no associative arrays, no mapfile, no ${x,,}, no &>>, no |&, no coproc)
      expect(text, name).not.toMatch(/declare -A|mapfile|readarray|\$\{[A-Za-z_]+(,,|\^\^)\}|&>>|\|&|coproc/);
      // (every rm names what it removes so that an empty word cannot widen it)
      for (const line of text.split('\n').filter((one) => /\brm -r?f/.test(one))) {
        expect(line, `${name}: ${line.trim()}`).toMatch(/rm -r?f ("\$\{[A-Z]+:\?\}|"\$[A-Z]\/|"\$T")/);
      }
    }
    const fresh: string = readFileSync(`${kit}/fresh.sh`, 'utf8');
    expect(fresh).toContain('KEPT="$PROJECT/Saved/QuickStart/made-from.txt"');
    // (the only writes: the note, by way of a file beside it)
    const writes = fresh.split('\n').filter((one) => /(^|[^2&])>\s*"\$/.test(one));
    expect(writes.map((one) => one.trim())).toEqual(['printf \'%s\\n\' "$NOTE" > "$KEPT.new" && mv -f "$KEPT.new" "$KEPT" || exit 1']);
  });
});
