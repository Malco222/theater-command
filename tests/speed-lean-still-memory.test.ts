// What a memory saving leaves of the Mac's memory under a land battle: a pair for tc.Speed.LeanStill (25 Dec 2026).
// The whole-game thread's switch (off as it comes, on its own branch) lets the campaign table's largest still models
// give Unreal's editing copy of their points back. It saves memory, not frame time, so a frame rate cannot price it.
// The Mac's list gets speed-leanstill-nor: speed-wired-nor's flight again with the switch on by name and the watcher
// beside it, and Tools/speed_night/memside.py sets two flights' readings side by side. Held here: the reader on
// made-up readings (that it says nothing where two launches differ by themselves), and the piece's place, guard and
// launch words. Nothing here judges a flight.
// @ts-ignore (node's own modules: the test reads the night's script and runs the Mac's Python tool)
import { spawnSync } from 'node:child_process';
// @ts-ignore
import { mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

const tools = 'unreal/TheaterCommand/Tools/speed_night';
const tool = `${tools}/memside.py`;
const night: string = readFileSync(`${tools}/night-speed.sh`, 'utf8');
const watcher: string = readFileSync(`${tools}/wiredwatch.py`, 'utf8');
const reader: string = readFileSync(tool, 'utf8');
const python: string = String(spawnSync('sh', ['-c', 'command -v python3'], { encoding: 'utf8' }).stdout).trim();

// A watcher's file as wiredwatch.py writes it: 16 KB pages, a reading every half second for a hundred seconds.
// free, wired and compressor are levels in MB; pressed is how many MB are pressed over the run.
function readings(freeMB: number, wiredMB: number, compressorMB: number, pressedMB: number): string {
  const pages = (mb: number): number => Math.round(mb * 64);
  const out: string[] = ['# wiredwatch 1: the Mac\'s memory beside a flight (read only)', '# begun 1798000000.000 (2026-12-24 23:59:40 UTC)', '# page 16384 bytes'];
  for (let k = 0; k <= 200; k += 1) {
    // (the launch's first and last quarter are wild, and must not count)
    const wild = k < 50 || k > 150 ? 900 : 0;
    out.push(`${(1798000000 + k * 0.5).toFixed(3)}\tvm\t11.0\tfree=${pages(freeMB + wild)};active=1000;wired=${pages(wiredMB)};compressor=${pages(compressorMB)};`
      + `compressions=${pages(5000 + pressedMB * k / 200)};decompressions=${pages(100)};pageouts=${pages(7)};swapouts=0`);
    out.push(`${(1798000000 + k * 0.5 + 0.1).toFixed(3)}\tgpu\t30.0\tDevice Utilization %=55;In use system memory=123`);
  }
  out.push('# ended 1798000100.000 after 201 vm readings');
  return out.join('\n');
}
function run(files: Record<string, string>, extra: string[] = []): string {
  const dir: string = mkdtempSync(join(tmpdir(), 'speed-memside-'));
  const paths = Object.keys(files).map((name: string) => {
    writeFileSync(join(dir, name), files[name] + '\n');
    return join(dir, name);
  });
  const done = spawnSync(python, ['-I', tool, ...paths, ...extra], { encoding: 'utf8' });
  expect(done.status, String(done.stderr)).toBe(0);
  return String(done.stdout);
}

describe('two flights\' memory side by side on made-up readings (memside.py)', () => {
  it.skipIf(!python)('says the Mac had more room where pages were freed and fewer pressed', () => {
    const out = run({ 'speed-wired-nor.tsv': readings(300, 2400, 1900, 800), 'speed-leanstill-nor.tsv': readings(720, 2380, 1500, 250) });
    expect(out).toContain("The Mac's memory beside 2 flights (all programs together; MB):");
    expect(out).toContain('speed-wired-nor.tsv (100 s watched): at the middle 300 free, 2400 wired down, 1900 in the compressor; over the run 800 pressed, 0 unpressed, 0 paged out, 0 swapped out');
    expect(out).toContain('speed-leanstill-nor.tsv against speed-wired-nor.tsv: +420 free, -20 wired down, -400 in the compressor; over the run -550 pressed, +0 unpressed, +0 paged out, +0 swapped out  ->  the Mac had MORE room in this flight');
  });
  it.skipIf(!python)('says nothing where two launches differ by themselves', () => {
    const out = run({ 'a.tsv': readings(300, 2400, 1900, 800), 'b.tsv': readings(390, 2400, 1800, 700) });
    expect(out).toContain('under 150 MB either way: two launches differ by that themselves, so this says nothing');
    expect(out).not.toContain('MORE room');
    const less = run({ 'a.tsv': readings(900, 2400, 1000, 100), 'b.tsv': readings(300, 2400, 1900, 800) });
    expect(less).toContain('the Mac had LESS room in this flight');
  });
  it.skipIf(!python)('says plainly what it could not read', () => {
    const out = run({ 'a.tsv': readings(300, 2400, 1900, 800), 'empty.tsv': '# wiredwatch 1\n# vm_stat: not found or not understood on this machine: nothing watched' }, ['/nowhere/at-all.tsv']);
    expect(out).toContain('empty.tsv: no readings in it (was the watcher run on the Mac, beside the flight?)');
    expect(out).toContain('at-all.tsv: NOT READ (No such file or directory)');
    expect(out).not.toContain('against');
    const first = run({ 'empty.tsv': '# nothing', 'a.tsv': readings(300, 2400, 1900, 800) });
    expect(first).toContain('the first file gave nothing: no flight can be set against it');
    const none = spawnSync(python, ['-I', tool, '/tmp/one-only.tsv'], { encoding: 'utf8' });
    expect(none.status).toBe(2);
  });
  it('goes by the names the watcher writes, and writes nothing itself', () => {
    for (const name of ["'free'", "'wired'", "'compressor'", "'compressions'", "'decompressions'", "'pageouts'", "'swapouts'"]) {
      expect(watcher, name).toContain(name);
      expect(reader, name).toContain(name);
    }
    expect(watcher).toContain("out.write('%.3f\\tvm\\t%.1f\\t%s\\n'");
    expect(watcher).toContain("out.write('# page %s bytes\\n'");
    expect(reader).not.toMatch(/open\([^)]*['"][wa]b?['"]/);
    expect(reader).not.toMatch(/\bos\.(remove|unlink|rename|system)|subprocess|shutil/);
  });
});

describe('the Mac\'s list flies the battle again with the switch on, the watcher beside it', () => {
  const from = night.indexOf('\nleanstill() {');
  const fn = night.slice(from, night.indexOf('\n# what a row\'s own effects cost', from));
  it('stands right after the flight in his own window, in a list of forty-six', () => {
    const list = (night.split('\n').find((l: string) => l.startsWith('[ $# -gt 0 ] || set -- ')) ?? '').replace('[ $# -gt 0 ] || set -- ', '').trim().split(/\s+/);
    expect(list).toHaveLength(46);
    expect(list.indexOf('speed-leanstill-nor')).toBe(list.indexOf('speed-own-nor') + 1);
    expect(list.indexOf('speed-own-nor')).toBe(list.indexOf('speed-wired-nor') + 1);
    expect(night).toContain('forty-six pieces');
    expect(night).toContain('about 225 minutes in all');
  });
  it('flies only in a game that has the switch, and says why not otherwise', () => {
    expect(night).toContain('speed-leanstill-nor) if has "tc.Speed.LeanStill" Campaign/TheaterStillMesh.cpp; then once "$NOW$n" leanstill "$n"; '
      + 'else out "$n" "this game has no tc.Speed.LeanStill yet (the whole-game thread\'s 95f81118f not built in)"; fi;;');
  });
  it('is speed-wired-nor\'s launch with one word more, watched, and the game\'s own line is asked whether the switch took', () => {
    expect(from).toBeGreaterThan(0);
    expect(fn).toContain('MEMWATCH=1 fly "$D/tool/timed.sh" "$n" 660 take -TheaterLandLive=normandy-1944 "-TheaterLandScript={OUT}" -TheaterSet=tc.Speed.LeanStill=1; c=$?');
    expect(night).toContain('else MEMWATCH=1 fly "$D/tool/timed.sh" "$n" 660 take -TheaterLandLive=normandy-1944 "-TheaterLandScript={OUT}"; c=$?');
    expect(fn).toContain("grep -a -c 'Speed: tc.Speed.LeanStill set to 1 (-TheaterSet)'");
    expect(fn).toContain('[ -e "$WATCHER" ] || { echo "    $n: no wiredwatch.py beside this script or in $D/tool: nothing would be noted, not flown"; return 1; }');
    // (one -TheaterSet word only: the game reads one)
    expect(fn.match(/-TheaterSet=/g)).toHaveLength(1);
  });
  it('sets the night\'s plain flight beside it, and says so where there is none', () => {
    expect(fn).toContain('for f in "$O/wired/speed-wired-nor.tsv" "$D/speed/wired/speed-wired-nor.tsv"; do');
    expect(fn).toContain('python3 -I "$m" "$other" "$O/wired/$n.tsv"');
    expect(fn).toContain('no readings of speed-wired-nor from this night to set beside it: read in the speed thread');
    expect(fn.trimEnd().endsWith('return $c; }')).toBe(true);
  });
  it('says in its head what is right and what says nothing', () => {
    expect(night).toContain("#   speed-leanstill-nor 7 min  WHAT THE LEAN STILL MODELS LEAVE OF THE MAC'S MEMORY UNDER A BATTLE");
    expect(night).toContain('Two launches differ by some 150 MB themselves; under that the reader says so.');
    expect(reader).toContain('SAYS_NOTHING_MB = 150.0');
  });
});
