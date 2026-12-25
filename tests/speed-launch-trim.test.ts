// The game started without the engine add-ons it never touches (the whole-game thread's launch trim, 8cd7f0c8b on
// claude/project-thread-9ilk9l, Tools/launch_trim: a word on the launch line, -DisablePlugins=A,B,C, and no game code).
// A launch mounts 263 of Unreal's plugins and loads 250 libraries out of them, about 2.5 s of every launch on the Mac;
// whether this Mac's Unreal 5.8.4 takes the word at all is not known (it is seen in 5.4's source only).
// night-speed.sh's piece speed-launchtrim flies it on the Mac: speed-groundahead's sitting, as built first and last,
// each list once to throw away (a first launch with another set of plugins may make shaders anew), then B, A, A, B.
// Held here: the piece flies by name only and leaves itself out where the tree has no kit; a launch with a word is
// speed-groundahead's launch and that word, watched for coming up; a list that does not come up or is not taken is not
// flown again while the other still is; the disk is guarded; and nothing here puts a word on the game's own launch
// line (that is the Mac update manager's, and Brian is asked first).
// @ts-ignore (node's own modules: the test reads the night's script from the tree and runs its function in bash)
import { spawnSync } from 'node:child_process';
// @ts-ignore
import { existsSync, mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand';
const night: string = readFileSync(`${root}/Tools/speed_night/night-speed.sh`, 'utf8');
const fn = night.slice(night.indexOf('launchtrim() {'), night.indexOf('\n# a land battle opened and left, five times'));
const piece = night.slice(night.indexOf('  speed-launchtrim) if'), night.indexOf('  speed-groundahead) if'));
const ways = (): string[] => fn.match(/for way in ([^;]+);/)![1].trim().split(/\s+/);

/** The function run in bash on made-up launches: a stand-in kit, a stand-in fly that writes each launch's log. */
function flown(mode: string, env: Record<string, string> = {}): { out: string; code: number; words: string[] } {
  const dir: string = mkdtempSync(join(tmpdir(), 'launchtrim-'));
  writeFileSync(join(dir, 'fn.sh'), fn);
  writeFileSync(join(dir, 'trimwords.py'), [
    'import sys',
    "print('-DisablePlugins=' + ('B1,B2,B3,B4' if sys.argv[sys.argv.index('--list') + 1] == 'B' else 'A1,A2'))",
    "print('a second line the piece does not take')", ''].join('\n'));
  writeFileSync(join(dir, 'trimread.py'), "import sys\nfor a in sys.argv[1:]: print('READ ' + a.split('=')[0])\n");
  const script = `
    T="$1"; MODE="$2"; for a in "\${@:3}"; do export "$a"; done; D="$T/d"; O="$T/o"; TC="$T/tc"; W="$T/w"; AHEAD="$T/ahead"; TRIM="$T"; ENGSRC="$T/no-such-source.cpp"
    mkdir -p "$D/logs" "$O" "$W" "$AHEAD"; echo "a step" > "$AHEAD/ground-ahead.steps.txt"; : > "$T/flown"; END=$(( $(date +%s) + 3600 ))
    clean() { cat; }
    initcap() { echo "$1 $INITCAP" >> "$T/watched"; }
    fly() { local n="$2" lim="$3" a word="-"; shift 4; for a in "$@"; do case "$a" in -DisablePlugins=*) word="$a";; esac; done
      echo "$word $lim $*" >> "$T/flown"
      { case "$MODE:$word" in
          *:-|nottaken:*) for a in 1 2 3 4 5; do echo "LogPluginManager: Mounting Engine plugin P$a"; done; echo "LogInit: Display: Engine is initialized.";;
          deadB:-DisablePlugins=B*) echo "LogPluginManager: Mounting Engine plugin P1";;
          *) echo "LogPluginManager: Mounting Engine plugin P1"; echo "LogInit: Display: Engine is initialized.";;
        esac; } > "$D/logs/$n.log"; return 0; }
    . "$T/fn.sh"
    launchtrim speed-launchtrim; echo "RC=$?"`;
  const ran = spawnSync('bash', ['-c', script, 'x', dir, mode, ...Object.entries(env).map(([k, v]) => `${k}=${v}`)], { encoding: 'utf8' });
  const out = `${ran.stdout}${ran.stderr}`;
  const words = (readFileSync(join(dir, 'flown'), 'utf8') as string).split('\n').filter(Boolean);
  return { out, code: Number(out.match(/RC=(\d+)/)?.[1] ?? -1), words };
}
const lists = (words: string[]): string => words.map((w) => (w.startsWith('-DisablePlugins=B') ? 'B' : w.startsWith('-DisablePlugins=A') ? 'A' : '-')).join(' ');

describe('speed-launchtrim: the game started without the engine add-ons it never touches', () => {
  it('flies by name only, and only where the tree has the whole-game thread\'s kit', () => {
    const list = night.split('\n').find((l) => l.startsWith('[ $# -gt 0 ] || set -- '))!;
    expect(list).not.toContain('speed-launchtrim');
    expect(night).toMatch(/#   speed-launchtrim 11 min  BY NAME ONLY/);
    expect(piece).toContain('[ ! -e "$TRIM/trimwords.py" ] || [ ! -e "$TRIM/trimread.py" ]');
    expect(piece).toContain('once "$NOW$n" launchtrim "$n"');
    expect(night).toContain('TRIM="$T/launch_trim"');
  });

  it('opens and closes as built, throws each list\'s first launch away, and judges the lists in balance', () => {
    const w = ways();
    expect(w).toEqual(['-', 'Bt', 'At', 'B', 'A', 'A', 'B', '-']);
    expect(w.indexOf('Bt')).toBeLessThan(w.indexOf('B'));
    expect(w.indexOf('At')).toBeLessThan(w.indexOf('A'));
    expect(fn).toContain('kind="$kind, its first launch (not judged)"');
  });

  it('a launch is speed-groundahead\'s own, with the word and nothing else added', () => {
    const mine = fn.match(/fly "\$D\/tool\/timed\.sh" "\$n" "\$lim" take (.*?); c=\$\?/)![1];
    const theirs = night.match(/groundahead_once\(\) \{[^\n]*\n\s+fly "\$D\/tool\/timed\.sh" "\$n" 150 take (.*?); c=\$\?/)![1];
    expect(mine.replace('$O/launchtrim/', '$O/groundahead/').replace(' ${4:+"$4"}', '')).toBe(theirs.replace(' "${@:2}"', ''));
    // the words come from the tree's kit and this engine's own first launch; no slimmer or wider list is asked
    expect(fn).toContain('"$TRIM/trimwords.py" --list B "$O/launchtrim/$n-1.log"');
    expect(fn).toContain('"$TRIM/trimwords.py" --list A "$O/launchtrim/$n-1.log"');
    expect(fn).not.toMatch(/--lean|--keep-tools|--also/);
  });

  it('puts no word on the game\'s own launch line', () => {
    expect(fn).not.toMatch(/\.uproject|DefaultEngine|DefaultGame|run\.sh|sed -i|>>/);
    expect(fn).toContain("the game's own launch line is the Mac update manager's, and Brian is asked first");
  });

  it('flies all eight where the word is taken, the words in the order of the ways', () => {
    const r = flown('taken');
    expect(lists(r.words)).toBe('- B A B A A B -');
    expect(r.code).toBe(0);
    // the thrown-away launches get the longer limit, the others speed-groundahead's
    expect(r.words.map((w) => w.split(' ')[1])).toEqual(['150', '300', '300', '150', '150', '150', '150', '150']);
    expect(r.out).toContain('READ as built');
    expect(r.out).toContain('READ list B, its first launch (not judged)');
    expect(r.out).toMatch(/list B asks 4 off in \d+ letters, list A 2 in/);
    expect(r.out).toContain('TO LOOK AT');
  });

  it('watches every launch with a word for coming up, and none as built', () => {
    expect(fn).toContain('[ -n "${4:-}" ] && { INITCAP="$cap" initcap "$n" & wp=$!; }');
    expect(fn).toContain('launchtrim_once "$n-$i" "${TRIMCAP1:-150}" 300 "$word"');
    expect(fn).toContain('launchtrim_once "$n-$i" "${TRIMCAP:-60}" 150 "$word"');
    expect(fn).toContain('launchtrim_once "$n-$i" 0 150;;');
  });

  it('flies neither list again after the engine mounted everything all the same, and that is an answer', () => {
    const r = flown('nottaken');
    expect(lists(r.words)).toBe('- B A -');
    expect(r.out.match(/THE WORD WAS NOT TAKEN/g)).toHaveLength(2);
    expect(r.out).toContain('no judged launch flew with a list');
    expect(r.code).toBe(0);
  });

  it('drops a list that does not come up, still flies the careful one, and ends unmarked', () => {
    const r = flown('deadB');
    expect(lists(r.words)).toBe('- B A A A -');
    expect(r.out).toContain('THE GAME DID NOT COME UP WITH LIST B');
    expect(r.out).toContain('(list B): left out: list B is not flown again after its launch above');
    expect(r.code).toBe(1);
  });

  it('looks into the engine\'s own source first where the Mac has it', () => {
    // (no source on the Mac: the first launch with a word tells)
    const none = flown('taken', { TRIMENG: '/no/such/PluginManager.cpp' });
    expect(none.words).toHaveLength(8);
    expect(none.out).toContain('no engine source at /no/such/PluginManager.cpp');
    const dir: string = mkdtempSync(join(tmpdir(), 'launchtrim-src-'));
    writeFileSync(join(dir, 'without.cpp'), 'FParse::Value(CmdLine, TEXT("EnablePlugins="), Names);\n');
    writeFileSync(join(dir, 'with.cpp'), 'FParse::Value(CmdLine, TEXT("DisablePlugins="), Names);\n');
    const no = flown('taken', { TRIMENG: join(dir, 'without.cpp') });
    expect(no.words).toHaveLength(0);
    expect(no.out).toContain("THIS ENGINE'S PLUGIN MANAGER DOES NOT NAME DisablePlugins IN ITS SOURCE");
    expect(no.code).toBe(0);
    const yes = flown('taken', { TRIMENG: join(dir, 'with.cpp') });
    expect(yes.words).toHaveLength(8);
    expect(yes.out).toContain("this engine's plugin manager names the word in its source (1 lines of with.cpp)");
  });

  it('is not begun on a full disk, and flies no further word once the words have eaten the disk', () => {
    const full = flown('taken', { TRIMFREE: '2100' });
    expect(full.words).toHaveLength(0);
    expect(full.out).toContain('not begun: 2100 MB free');
    expect(full.code).toBe(1);
    const eaten = flown('taken', { TRIMFREE: '9000', TRIMFREE1: '8100' });
    expect(lists(eaten.words)).toBe('- B -');
    expect(eaten.out).toContain('THE LAUNCHES WITH A WORD HAVE TAKEN 900 MB OF THE DISK');
    expect(eaten.code).toBe(1);
  });

  it('where the tree has the kit, the kit still speaks as this piece reads it', () => {
    const kit = `${root}/Tools/launch_trim`;
    if (!existsSync(`${kit}/trimwords.py`)) return;
    const words: string = readFileSync(`${kit}/trimwords.py`, 'utf8');
    expect(words).toContain('--list');
    expect(words).toContain('-DisablePlugins=');
    const first = (spawnSync('python3', ['-I', `${kit}/trimwords.py`, '--list', 'B'], { encoding: 'utf8' }).stdout as string).split('\n')[0];
    expect(first.startsWith('-DisablePlugins=')).toBe(true);
    expect(readFileSync(`${kit}/trimread.py`, 'utf8')).toContain('THE WORD WAS NOT TAKEN');
  });
});
