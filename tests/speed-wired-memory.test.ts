// What stutters Normandy on a warm Mac: the chip's heat or the Mac's memory (the Mac's speed list, piece speed-wired-nor).
// Normandy's live battle stutters for about a second, again and again, on a warm MacBook Air: the chip five to ten
// times slower with nothing made, in rows about 4.3 s apart, the same battle from the same place smooth on a cool one.
// That was read as the fanless Mac holding its chip back. A second reading came up on 25 December from reports of
// other Metal programs and of Unreal 5.8 on Apple silicon: since macOS 15 the system takes a program's graphics memory
// out of residency some seconds after its last declared use and wires it back at the next, and every pass waits
// meanwhile. The two part in what the Mac itself can be seen doing: with the memory at work the Mac's wired memory
// moves by hundreds of MB in step with the stutters and the chip stands idle inside them; with the chip held back
// wired memory stays level and the chip is busy.
// So the piece flies Normandy as built, unbilled, with a watcher beside it (wiredwatch.py: vm_stat five times a
// second, the graphics driver's own counts by ioreg every 0.4 s, sysctl iogpu once), and wiredstorm.py sets the
// readings under the log's stutters.
// Held here: that the watcher ONLY READS (no right beyond the user's, nothing set on the Mac) and always ends (its own
// limit, the script's end, the stop by its number), the piece's place and launch words, and the reader on made-up
// flights of each kind, with the cases in which it must say nothing. Nothing here judges: a help for the one who does.
// @ts-ignore (node's own modules: the test reads the Mac's scripts from the tree and runs the two Python tools)
import { spawnSync } from 'node:child_process';
// @ts-ignore
import { chmodSync, mkdirSync, mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

const tools = 'unreal/TheaterCommand/Tools/speed_night';
const night: string = readFileSync(`${tools}/night-speed.sh`, 'utf8');
const watcher = `${tools}/wiredwatch.py`;
const reader = `${tools}/wiredstorm.py`;
const watcherText: string = readFileSync(watcher, 'utf8');
const python: string = String(spawnSync('sh', ['-c', 'command -v python3'], { encoding: 'utf8' }).stdout).trim();

const PAGE = 16384;
const T0 = Date.UTC(2026, 11, 27, 5, 0, 0) / 1000;

function stamp(t: number, frame: number): string {
  const d = new Date(Math.round(t * 1000));
  const two = (n: number): string => String(n).padStart(2, '0');
  return `[${d.getUTCFullYear()}.${two(d.getUTCMonth() + 1)}.${two(d.getUTCDate())}-${two(d.getUTCHours())}.${two(d.getUTCMinutes())}.${two(d.getUTCSeconds())}:`
    + `${String(d.getUTCMilliseconds()).padStart(3, '0')}][${String(frame % 1000).padStart(3, ' ')}]`;
}

/** A made-up log of one Normandy flight of 300 s: a stutter of eight long frames at each of `starts` (s into the run). */
function madeUpLog(starts: number[], hours = 0): string {
  const lines: string[] = [`${stamp(T0 + hours * 3600, 0)}LogTheater: Display: Land battle: the field is laid`];
  let frame = 1;
  for (let s = 5; s <= 300; s += 5) {
    for (const a of starts.filter((x: number) => x >= s - 5 && x < s)) {
      for (let k = 1; k <= 8; k++) {
        lines.push(`${stamp(T0 + hours * 3600 + a + 0.07 * k, frame++)}LogTheater: Display: Speed: a long frame, 70 ms (game 8.0, draw 12.0, graphics chip ${40 + 5 * k}.0 ms); its jobs in ms: Slate 2.0`);
      }
    }
    lines.push(`${stamp(T0 + hours * 3600 + s, frame += 250)}LogTheater: Display: Speed: the machine: heat serious (2 of 4)`);
  }
  lines.push(`${stamp(T0 + hours * 3600 + 301, frame)}LogTheater: Display: Land battle: ended at 4.9 minutes`);
  return lines.join('\n') + '\n';
}

/** A made-up watcher's file beside that flight: wired memory at 7,000 MB with a ripple of 3 MB, and where `dips` is true a
 * fall of 400 MB from 0.4 s before each stutter to its end with the chip 35% busy inside it; `till` s of the run are covered. */
function madeUpWatch(starts: number[], dips: boolean, till = 310, pressed = false): string {
  const lines: string[] = ['# wiredwatch 1: the Mac\'s memory beside a flight (read only)', `# begun ${(T0 - 20).toFixed(3)} (made up)`, `# page ${PAGE} bytes`,
    '# macOS: 27.2.1', '# memory bytes: 25769803776', '# sysctl iogpu: iogpu.wired_lwm_mb: 0; iogpu.wired_limit_mb: 0; iogpu.disable_wired_collector: 0',
    '# gpu command: ioreg -r -d 1 -w 0 -c IOAccelerator'];
  let compressions = 1000;
  for (let k = 0; -20 + 0.2 * k <= till; k++) {
    const s = -20 + 0.2 * k;
    const inside = starts.some((a: number) => s >= a - 0.4 && s <= a + 0.56);
    const mb = 7000 + 3 * Math.sin(k / 7) - (dips && inside ? 400 : 0);
    if (pressed && inside) compressions += 800;
    lines.push(`${(T0 + s).toFixed(3)}\tvm\t5.0\tfree=90000;active=400000;inactive=300000;spec=1000;wired=${Math.round(mb * 1048576 / PAGE)};purgeable=100;purged=5;`
      + `stored=20000;compressor=9000;decompressions=500;compressions=${compressions};pageins=7000;pageouts=3;swapins=0;swapouts=10`);
    if (k % 2 === 0) {
      const busy = dips && starts.some((a: number) => s >= a && s <= a + 0.56) ? 35 : 97;
      lines.push(`${(T0 + s + 0.01).toFixed(3)}\tgpu\t17.0\tDevice Utilization %=${busy};Renderer Utilization %=${busy};In use system memory=${Math.round((mb - 1800) * 1048576)};Alloc system memory=8493465600`);
    }
  }
  lines.push('# ended');
  return lines.join('\n') + '\n';
}

function read(log: string, watch: string, extra: string[] = []): string {
  const dir = mkdtempSync(join(tmpdir(), 'wired-'));
  writeFileSync(join(dir, 'speed-wired-nor.log'), log);
  writeFileSync(join(dir, 'speed-wired-nor.tsv'), watch);
  const r = spawnSync(python, ['-I', reader, ...extra, join(dir, 'speed-wired-nor.log'), join(dir, 'speed-wired-nor.tsv')], { encoding: 'utf8' });
  expect(r.status).toBe(0);
  return String(r.stdout);
}

const ROW: number[] = [];
for (let a = 130; a < 200; a += 4.3) ROW.push(Math.round(a * 10) / 10);

describe('the watcher beside a flight (wiredwatch.py)', () => {
  it('only reads: three commands of the Mac, none with a right beyond the user\'s, none that sets anything', () => {
    expect(watcherText).not.toMatch(/sudo/);
    const lists = [...watcherText.matchAll(/\[('[^\]\n]+')\]/g)].map((m: RegExpMatchArray) => m[1].replace(/'/g, '').split(', '));
    const commands = lists.filter((w: string[]) => ['vm_stat', 'ioreg', 'sysctl', 'sw_vers'].includes(w[0]));
    expect(commands.map((w: string[]) => w.join(' ')).sort()).toEqual([
      'ioreg -r -d 1 -w 0 -c AGXAccelerator', 'ioreg -r -d 1 -w 0 -c IOAccelerator', 'sw_vers -productVersion', 'sysctl -n hw.memsize', 'sysctl iogpu',
      'vm_stat', 'vm_stat'].sort());
    // (sysctl writes with -w or name=value: neither is in it; and it starts nothing else)
    expect(watcherText).not.toMatch(/sysctl[^\n]*(-w|=\s*\d)/);
    expect([...watcherText.matchAll(/subprocess\.(\w+)\(/g)].map((m: RegExpMatchArray) => m[1])).toEqual(['run']);
    expect(watcherText).not.toMatch(/os\.(system|remove|unlink|rename)|shutil|shell=True/);
  });

  it('writes the Mac\'s settings once and a row a reading, and ends at its limit', () => {
    const dir = mkdtempSync(join(tmpdir(), 'watch-'));
    const bin = join(dir, 'bin');
    mkdirSync(bin);
    const fake: Record<string, string> = {
      vm_stat: 'cat <<T\nMach Virtual Memory Statistics: (page size of 16384 bytes)\nPages free:                               51234.\nPages wired down:                        430000.\n'
        + '"Translation faults":                 987654321.\nPages occupied by compressor:             45678.\nCompressions:                            567890.\nSwapouts:                                     0.\nT',
      ioreg: 'cat <<\'T\'\n+-o AGXAcceleratorG15G  <class AGXAcceleratorG15G, registered>\n    {\n      "PerformanceStatistics" = {"Alloc system memory"=8695758848,"Renderer Utilization %"=96,'
        + '"Device Utilization %"=97,"In use system memory"=5598969856}\n    }\nT',
      sysctl: 'case "$*" in iogpu) printf \'iogpu.wired_lwm_mb: 0\\niogpu.wired_limit_mb: 0\\niogpu.disable_wired_collector: 0\\n\';; "-n hw.memsize") echo 25769803776;; *) exit 1;; esac',
      sw_vers: 'echo 27.2.1',
    };
    for (const [name, body] of Object.entries(fake)) {
      writeFileSync(join(bin, name), `#!/bin/bash\n${body}\n`);
      chmodSync(join(bin, name), 0o755);
    }
    const out = join(dir, 'w.tsv');
    const began = Date.now();
    const r = spawnSync(python, ['-I', watcher, out, '1.1'], { encoding: 'utf8', env: { PATH: `${bin}:/usr/bin:/bin` } });
    expect(r.status).toBe(0);
    expect(Date.now() - began).toBeLessThan(6000);
    const text: string = readFileSync(out, 'utf8');
    expect(text).toContain('# page 16384 bytes');
    expect(text).toContain('# macOS: 27.2.1');
    expect(text).toContain('# sysctl iogpu: iogpu.wired_lwm_mb: 0; iogpu.wired_limit_mb: 0; iogpu.disable_wired_collector: 0');
    expect(text).toContain('# gpu command: ioreg -r -d 1 -w 0 -c IOAccelerator');
    const vm = text.split('\n').filter((l: string) => l.split('\t')[1] === 'vm');
    const gpu = text.split('\n').filter((l: string) => l.split('\t')[1] === 'gpu');
    expect(vm.length).toBeGreaterThanOrEqual(3);
    expect(vm.length).toBeLessThanOrEqual(8);
    expect(gpu.length).toBeGreaterThanOrEqual(2);
    expect(vm[0].split('\t')[3]).toBe('free=51234;wired=430000;compressor=45678;compressions=567890;swapouts=0');
    expect(gpu[0].split('\t')[3]).toBe('Alloc system memory=8695758848;Renderer Utilization %=96;Device Utilization %=97;In use system memory=5598969856');
    expect(text.trimEnd().split('\n').pop()).toMatch(/^# ended [\d.]+ after \d+ vm readings$/);
  });

  it('says so and watches nothing on a machine without the Mac\'s commands', () => {
    const dir = mkdtempSync(join(tmpdir(), 'watch-'));
    mkdirSync(join(dir, 'none'));
    const out = join(dir, 'w.tsv');
    const r = spawnSync(python, ['-I', watcher, out, '5'], { encoding: 'utf8', env: { PATH: join(dir, 'none') } });
    expect(r.status).toBe(0);
    expect(readFileSync(out, 'utf8')).toContain('# vm_stat: not found or not understood on this machine: nothing watched');
  });
});

describe('the piece in the Mac\'s list (speed-wired-nor)', () => {
  const names = night.match(/^\[ \$# -gt 0 \] \|\| set -- (.+)$/m)![1].split(' ');
  const fn = night.slice(night.indexOf('wired() {'), night.indexOf('# the switch as it ships, through the town fight at Tula'));
  const fly = night.slice(night.indexOf('\nfly() {'), night.indexOf('\nPARTS="'));

  it('flies after a quarter of an hour of other battles, for it needs a warm Mac; its billed twin by name only', () => {
    expect(names[names.indexOf('speed-hold60-vin') + 1]).toBe('speed-wired-nor');
    expect(names.indexOf('speed-wired-nor')).toBeGreaterThan(names.indexOf('speed-crowns-nor'));
    expect(names).not.toContain('speed-wiredbill-nor');
    expect(night).toContain('  speed-wired-nor) once "$NOW$n" wired "$n";;');
    expect(night).toContain('  speed-wiredbill-nor) once "$NOW$n" wired "$n" bill;;');
    expect(night).toMatch(/^#   speed-wired-nor +7 min +WHAT STUTTERS NORMANDY ON A WARM MAC, THE CHIP'S HEAT OR THE MAC'S MEMORY/m);
    expect(night).toContain('IT NEEDS A WARM MAC');
  });

  it('flies Normandy as built with nothing set, the watcher beside it', () => {
    expect(fn).toContain('MEMWATCH=1 fly "$D/tool/timed.sh" "$n" 660 take -TheaterLandLive=normandy-1944 "-TheaterLandScript={OUT}"; c=$?');
    expect(fn).toContain('MEMWATCH=1 price "$n" -TheaterLandLive=normandy-1944 "-TheaterLandScript={OUT}"; c=$?');
    expect(fn).not.toMatch(/-TheaterSet=|-TheaterLookTime=|-TheaterR2With/);
    expect(fn).toContain('python3 -I "$b" "$L" "$O/wired/$n.tsv"');
    // (without the watcher there is nothing to read: the piece is not flown and not marked)
    expect(fn).toContain('[ -e "$WATCHER" ] || { echo "    $n: no wiredwatch.py beside this script or in $D/tool: nothing would be noted, not flown"; return 1; }');
  });

  it('starts the watcher only where asked, with a limit and the script\'s own number, and stops it by its number', () => {
    expect(fly).toContain('if [ -n "$MEMWATCH" ] && [ -e "$WATCHER" ]; then mkdir -p "$O/wired"; python3 -I "$WATCHER" "$O/wired/$n.tsv" 900 $$ & wp=$!; fi');
    expect(fly).toContain('if [ -n "$wp" ]; then kill "$wp" 2>/dev/null; wait "$wp" 2>/dev/null');
    expect(night).not.toMatch(/^MEMWATCH=|export MEMWATCH/m);
    expect(night).not.toMatch(/killall|pkill/);
    expect(night).not.toMatch(/sudo/);
  });
});

describe('the readings under the stutters (wiredstorm.py)', () => {
  it('reads wired memory that moves with the stutters and an idle chip as the memory', () => {
    const out = read(madeUpLog(ROW), madeUpWatch(ROW, true));
    expect(out).toContain(`the flight: ${ROW.length} stutters (chip 30 ms and over), ${ROW.length - 1} of them 3.5 to 5.5 s after the one before (middle gap 4.30 s); heat levels met: 2`);
    expect(out).toMatch(/in \d+ quiet windows of 3\.5 s it moves [3-6] MB at the middle/);
    expect(out).toMatch(new RegExp(`round the stutters it moves 40\\d MB at the middle \\(the most 40\\d MB\\): ${ROW.length} of ${ROW.length} stutters at the bar of 32 MB or over it \\(quiet windows: 0 of \\d+\\)`));
    expect(out).toMatch(/wired memory's own beat: it best repeats itself after 4\.[2-4] s/);
    expect(out).toMatch(/READS AS: THE MEMORY READING\. Wired memory moves with the stutters \(17 of 17; quiet windows 0 of \d+\)\. The chip stands idler inside them \(\d+% against 97%\): it waits, it is not held back\./);
  });

  it('reads level wired memory and a busy chip as not the memory', () => {
    const out = read(madeUpLog(ROW), madeUpWatch(ROW, false));
    expect(out).toContain(`0 of ${ROW.length} stutters at the bar of 32 MB or over it`);
    expect(out).toContain('no fall of wired memory of 32 MB or more within a second in the whole flight');
    expect(out).toContain('READS AS: NOT THE MEMORY, by this measure. Wired memory stays level through the stutters (0 of 17 at the bar). The chip is as busy inside them as outside (97% against 97%): held back, or more to draw.');
    expect(out).not.toContain('third reading');
  });

  it('names a third reading where the Mac compresses memory in the stutters\' seconds', () => {
    const out = read(madeUpLog(ROW), madeUpWatch(ROW, false, 310, true));
    expect(out).toMatch(/The Mac's compressions fall in the stutters' seconds \([\d,]+ of [\d,]+ pages in \d+% of the time\): memory running short is a third reading\./);
  });

  it('says nothing of a flight without stutters, of readings that miss them, or of another flight\'s file', () => {
    expect(read(madeUpLog([]), madeUpWatch([], false))).toContain('READS AS: nothing. Only 0 stutters in this flight (heat levels met: 2)');
    expect(read(madeUpLog(ROW), madeUpWatch(ROW, true, 120))).toContain(`READS AS: nothing. The readings cover only 0 of the flight's ${ROW.length} stutters`);
    expect(read(madeUpLog(ROW, 20), madeUpWatch(ROW, true))).toContain('THE READINGS ARE FROM ANOTHER TIME (the log begins +20.0 h from the watcher\'s start)');
    expect(read(madeUpLog(ROW), '# wiredwatch 1\n# vm_stat: not found or not understood on this machine: nothing watched\n')).toContain('NO READINGS in speed-wired-nor.tsv');
  });

  it('shifts a log that stands whole hours from the watcher\'s clock, and says so', () => {
    const out = read(madeUpLog(ROW, -5), madeUpWatch(ROW, true));
    expect(out).toContain('THE LOG\'S CLOCK STANDS -5.0 h FROM THE WATCHER\'S: shifted by that');
    expect(out).toContain('READS AS: THE MEMORY READING.');
  });
});
