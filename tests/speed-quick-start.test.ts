// The seconds before the engine is started at all (the whole-game thread's quick start, 4bd265d1c on
// claude/project-thread-9ilk9l, Tools/quick_start: a kit, and a patch to the Play icon that is NOT laid on).
// The Play icon does four things at every double-click before Unreal starts: the build tool, the rules' bundle, the
// music's and the sounds' stamps. Where nothing changed they end as they began, some 4 to 5 s by one Mac figure and the
// cloud's. The kit's fresh.sh would say so in a fraction of a second; its time.sh prices both on the Mac.
// night-speed.sh's piece speed-quickstart runs those two read-only looks. Held here: it flies by name only and launches
// nothing; it leaves itself out where the tree has no kit; the build tool is asked only when the Mac's keeper says so
// (on a tree that is not built it would compile); what stands in the way of the quick look is printed for the
// whole-game thread; and nothing here lays the patch on the Play icon (Brian is asked first, and not by this piece).
// @ts-ignore (node's own modules: the test reads the night's script from the tree and runs its function in bash)
import { spawnSync } from 'node:child_process';
// @ts-ignore
import { chmodSync, existsSync, mkdirSync, mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand';
const night: string = readFileSync(`${root}/Tools/speed_night/night-speed.sh`, 'utf8');
const fn = night.slice(night.indexOf('quickstart() {'), night.indexOf('\n# the game started without the engine add-ons it never touches'));
const piece = night.slice(night.indexOf('  speed-quickstart) if'), night.indexOf('  speed-calmtour) if'));

/** The function run in bash against a stand-in kit that writes down the words it was started with. */
function looked(mode: string, env: Record<string, string> = {}): { out: string; code: number; asked: string[]; kept: string[] } {
  const dir: string = mkdtempSync(join(tmpdir(), 'quickstart-'));
  const kit = join(dir, mode === 'elsewhere' ? 'play' : 'game', 'Tools', 'quick_start');
  writeFileSync(join(dir, 'fn.sh'), fn);
  if (mode !== 'nokit') {
    mkdirSync(kit, { recursive: true });
    writeFileSync(join(kit, 'fresh.sh'), [
      `echo "fresh.sh $*" >> "${dir}/asked"`,
      mode === 'barred'
        ? 'echo "no note can be written: 2 files under Tools are not in the commit (Tools/night-1226/x.sh)" >&2; exit 1'
        : 'echo "commit abc1234"; echo "code built 123 456"; echo "rules 789"', ''].join('\n'));
    writeFileSync(join(kit, 'time.sh'), [
      `echo "time.sh $*" >> "${dir}/asked"`,
      'echo "Quick start: the Play icon\'s four checks, timed on Darwin arm64, 3 run(s)"',
      mode === 'silent' ? 'exit 3' : '',
      `for r in 1 2 3; do echo "run $r:$([ "$1" = --with-build ] && echo " the build tool 2.9 s;") the rules' bundle 0.7 s${mode === 'failed' ? ' (IT FAILED, exit 1)' : ''}; the music's stamp 0.03 s; the sounds' stamp 1.1 s; the quick look 0.2 s"; done`,
      'echo "in the middle: the four 4.7 s, the quick look 0.2 s"', ''].join('\n'));
    chmodSync(join(kit, 'fresh.sh'), 0o755);
    chmodSync(join(kit, 'time.sh'), 0o755);
  }
  const script = `
    T="$1"; for a in "\${@:2}"; do export "$a"; done; P="$T/game"; O="$T/o"; TC="$T/tc"; mkdir -p "$P" "$O"; : > "$T/asked"
    clean() { cat; }
    fly() { echo "A LAUNCH" >> "$T/asked"; }
    . "$T/fn.sh"
    quickstart speed-quickstart; echo "RC=$?"; ls "$O/quickstart" 2>/dev/null | sed 's/^/KEPT /'`;
  const given = Object.entries(env).map(([k, v]) => `${k}=${v.replace('$T', dir)}`);
  const ran = spawnSync('bash', ['-c', script, 'x', dir, ...given], { encoding: 'utf8' });
  const out = `${ran.stdout}${ran.stderr}`;
  return {
    out, code: Number(out.match(/RC=(\d+)/)?.[1] ?? -1),
    asked: (readFileSync(join(dir, 'asked'), 'utf8') as string).split('\n').filter(Boolean),
    kept: [...out.matchAll(/^KEPT (.+)$/gm)].map((m) => m[1]),
  };
}

describe('speed-quickstart: the seconds before the engine is started at all', () => {
  it('flies by name only, launches nothing, and leaves itself out of a tree without the kit', () => {
    const list = night.match(/^\[ \$# -gt 0 \] \|\| set -- (.+)$/m);
    expect(list).not.toBeNull();
    expect(list![1]).not.toContain('speed-quickstart');
    expect(night).toMatch(/^#   speed-quickstart  1 min  BY NAME ONLY/m);
    expect(piece).toContain('if [ ! -e "${QSTREE:-$P}/Tools/quick_start/fresh.sh" ]; then out "$n" "no Tools/quick_start in ${QSTREE:-$P}');
    expect(piece).toContain('else once "$NOW$n" quickstart "$n"; fi;;');
    expect(piece.trim().split('\n')).toHaveLength(1);
    expect(fn).not.toMatch(/\bfly\b|timed\.sh|run\.sh/);
    // (the Mac's bash is 3.2: a case inside $( ) does not parse there)
    expect(fn).not.toMatch(/\$\([^)]*\bcase\b/);
    const none = looked('nokit');
    expect(none.code).toBe(1);
    expect(none.out).toContain('no Tools/quick_start in');
    expect(none.asked).toEqual([]);
  });

  it('asks the quick look for its note and prices the four without the build tool, and is marked', () => {
    const r = looked('plain');
    expect(r.asked).toEqual(['fresh.sh key', 'time.sh ']);
    expect(r.code).toBe(0);
    expect(r.out).toContain('the build tool is not asked (QSBUILD=1 asks it, and on a tree that is not built it would compile)');
    expect(r.out).toContain('the quick look can write its note on this tree (3 lines');
    expect(r.out).toMatch(/run 3: the rules' bundle 0\.7 s; the music's stamp 0\.03 s; the sounds' stamp 1\.1 s; the quick look 0\.2 s/);
    expect(r.out).toContain('in the middle: the four 4.7 s, the quick look 0.2 s');
    expect(r.out).toContain("The patch goes on only with Brian's yes");
    expect(r.kept.sort()).toEqual(['speed-quickstart.key.txt', 'speed-quickstart.time.txt']);
    expect(r.out).not.toContain('A LAUNCH');
  });

  it('asks the build tool only when told to', () => {
    const r = looked('plain', { QSBUILD: '1' });
    expect(r.asked).toEqual(['fresh.sh key', 'time.sh --with-build']);
    expect(r.out).toContain('the build tool is asked too (QSBUILD=1)');
    expect(r.out).toMatch(/run 1: the build tool 2\.9 s;/);
    expect(r.code).toBe(0);
  });

  it('prints what stands in the way of the quick look, and still prices the four', () => {
    const r = looked('barred');
    expect(r.out).toContain('THE QUICK LOOK CAN WRITE NO NOTE ON THIS TREE (exit 1)');
    expect(r.out).toContain('2 files under Tools are not in the commit (Tools/night-1226/x.sh)');
    expect(r.asked).toEqual(['fresh.sh key', 'time.sh ']);
    expect(r.code).toBe(0);
  });

  it('is not marked where time.sh gave no run, and says so where one of the four failed', () => {
    const silent = looked('silent');
    expect(silent.code).toBe(1);
    expect(silent.out).toContain('time.sh gave no line of a run (exit 3): not marked');
    const failed = looked('failed');
    expect(failed.code).toBe(0);
    expect(failed.out).toContain('ONE OF THE FOUR FAILED IN A RUN: its seconds are no price');
  });

  it("looks at another tree's kit when given one, for one the tree the Play icon starts", () => {
    const r = looked('elsewhere', { QSTREE: '$T/play' });
    expect(r.code).toBe(0);
    expect(r.out).toMatch(/the tree looked at: \S+\/play;/);
    expect(r.asked).toEqual(['fresh.sh key', 'time.sh ']);
  });

  it("changes nothing: no patch laid on, no note written, no file of the game's touched", () => {
    expect(fn).not.toMatch(/git apply|play\.patch|fresh\.sh"? (mark|forget)|\bmark\b.*fresh/);
    expect(fn).not.toMatch(/\brm\b|\bmv\b|>\s*"\$g/);
    expect(night.match(/quick_start/g)!.length).toBeGreaterThanOrEqual(4);
  });

  it("the kit itself, where this tree has it, is the one the piece's words fit", () => {
    const fresh = `${root}/Tools/quick_start/fresh.sh`;
    if (!existsSync(fresh)) {
      return; // (the whole-game thread's branch is not joined here yet)
    }
    expect(readFileSync(fresh, 'utf8')).toMatch(/^\s*key\)/m);
    expect(readFileSync(`${root}/Tools/quick_start/time.sh`, 'utf8')).toContain('--with-build');
    expect(readFileSync(`${root}/Tools/quick_start/time.sh`, 'utf8')).toMatch(/echo "\$LINE"/);
  });
});
