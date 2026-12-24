// The reader of a held view (the 3D game's night tools, Tools/speed_night/held.py): from a log of the in-battle timing
// with holds it lays out, one row a setting, the windows timed with the battle moving just before the hold and just
// after it is let go, beside the two readings of the standing picture, and what standing still saves of the graphics
// chip's and the RHI thread's time. That one table answers whether a busy fight is slow by what is in its picture or by
// what moves and is sent anew each frame. Held here: the reader's patterns read the lines as Look/WholeLook.cpp writes
// them (a reader that drifts from the game's wording would print an empty table on the one night that counts), its
// arithmetic on a made-up log, a game older than the held timing or the "sent in window" lines, and the night's own
// summary printing the table for both pieces that hold a view.
// @ts-ignore (node's own modules: the test reads the 3D game's sources from the tree and runs the reader)
import { spawnSync } from 'node:child_process';
// @ts-ignore
import { mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand';
const look = readFileSync(`${root}/Source/TheaterCommand/Look/WholeLook.cpp`, 'utf8');
const tool = `${root}/Tools/speed_night/held.py`;
const reader = readFileSync(tool, 'utf8');
const night = readFileSync(`${root}/Tools/speed_night/night-speed.sh`, 'utf8');

// (the game's own words for a line, filled as its UE_LOG would fill them)
const written = (begins: string, values: (number | string)[]): string => {
  const at = look.indexOf(`TEXT("${begins}`);
  expect(at, begins).toBeGreaterThan(0);
  const format = look.slice(at + 6, look.indexOf('")', at));
  let next = 0;
  const line = format.replace(/%(?:\.(\d)f|d|s)/g, (_whole: string, places?: string) => {
    const value = values[next++];
    expect(value, `${begins}: value ${next}`).toBeDefined();
    return places === undefined ? String(value) : Number(value).toFixed(Number(places));
  });
  expect(next, begins).toBe(values.length);
  return line;
};
const pattern = (name: string): RegExp => {
  const found = reader.match(new RegExp(`^${name} = re\\.compile\\(r"([^"]+)"\\)$`, 'm'));
  expect(found, name).not.toBeNull();
  return new RegExp(found![1]);
};

describe('the reader of a held view reads the game\'s own lines', () => {
  it('a moving window and what the chip was sent in it', () => {
    const window = written('Whole look timing: window %d, %s: %.1f frames a second', [37, 'unseen', 45.23, 12.881, 17.094, 22.176, 80, 1]);
    expect(window).toBe('Whole look timing: window 37, unseen: 45.2 frames a second (game 12.88 ms, draw 17.09 ms, graphics chip 22.18 ms), 80 frames timed, 1 longer than 0.1 s left out');
    expect(window.match(pattern('WINDOW'))?.slice(1)).toEqual(['37', 'unseen', '45.2', '12.88', '17.09', '22.18', '80']);
    const sent = written('Whole look timing: sent in window %d, %s: RHI thread', [37, 'unseen', 6.418, 2310.4]);
    expect(sent.match(pattern('SENT'))?.slice(1)).toEqual(['37', 'unseen', '6.42', '2310']);
    // (neither is taken for the other)
    expect(pattern('WINDOW').test(sent)).toBe(false);
    expect(pattern('SENT').test(window)).toBe(false);
  });

  it('a hold\'s beginning, its two readings under a setting, and its end', () => {
    const held = written('Whole look timing: view %d held, %.0f s after the field was laid', [2, 140.3, 'paused', 4, '/x/holdpairs']);
    expect(held.match(pattern('HOLD'))?.slice(1)).toEqual(['2', '140']);
    const first = written('Whole look timing: view %d, %s, %s: %.1f frames a second', [2, 'all', 'held still', 59.81, 3.1, 16.6, 14.2, 60, 2.1, 1840.2]);
    expect(first.match(pattern('READ'))?.slice(1)).toEqual(['2', 'all', 'held still', '59.8', '3.10', '16.60', '14.20', '60', '2.10', '1840']);
    const again = written('Whole look timing: view %d, %s, %s: %.1f frames a second', [2, 'all', 'held still again', 59.9, 3.05, 16.61, 14.31, 60, 2.31, 1902]);
    expect(again.match(pattern('READ'))?.[3]).toBe('held still again');
    // (the two names the game gives a reading, and no third)
    expect(look.match(/SayHeld\(TEXT\("([^"]+)"\)\);/g)).toEqual(['SayHeld(TEXT("held still"));', 'SayHeld(TEXT("held still again"));']);
    const gone = written('Whole look timing: view %d let go', [2]);
    expect(gone.match(pattern('GONE'))?.slice(1)).toEqual(['2']);
    // (the still's own line and the hold's beginning are no reading; a reading is no beginning)
    expect(pattern('READ').test(written('Whole look timing: view %d, %s: still %s', [2, 'all', '/x/held-2-all.png']))).toBe(false);
    expect(pattern('READ').test(held)).toBe(false);
    expect(pattern('HOLD').test(first)).toBe(false);
    // (a game with the held timing of 128995f16 and not yet the RHI thread's tail is read too)
    const older = 'Whole look timing: view 1, base, held still: 59.8 frames a second (game 3.10 ms, draw 16.60 ms, graphics chip 14.20 ms), 60 frames timed';
    expect(older.match(pattern('READ'))?.slice(1, 9)).toEqual(['1', 'base', 'held still', '59.8', '3.10', '16.60', '14.20', '60']);
    expect(older.match(pattern('READ'))?.[9]).toBeUndefined();
  });
});

const python = spawnSync('python3', ['--version']).status === 0;

describe.runIf(python)('the reader of a held view lays moving beside held', () => {
  const stamp = (seconds: number): string => {
    const whole = Math.floor(seconds);
    const text = (value: number): string => String(value).padStart(2, '0');
    return `[2026.12.26-${text(Math.floor(whole / 3600))}.${text(Math.floor(whole / 60) % 60)}.${text(whole % 60)}:${String(Math.round((seconds - whole) * 1000)).padStart(3, '0')}][123]LogTheater: Display: `;
  };
  const window = (at: number, n: number, name: string, fps: number, chip: number, rhi?: number, calls?: number): string =>
    `${stamp(at)}Whole look timing: window ${n}, ${name}: ${fps.toFixed(1)} frames a second (game 12.00 ms, draw 16.00 ms, graphics chip ${chip.toFixed(2)} ms), 80 frames timed, 0 longer than 0.1 s left out\n` +
    (rhi === undefined ? '' : `${stamp(at)}Whole look timing: sent in window ${n}, ${name}: RHI thread ${rhi.toFixed(2)} ms a frame, ${calls} draw calls\n`);
  const read = (at: number, view: number, name: string, which: string, chip: number, rhi?: number, calls?: number): string =>
    `${stamp(at)}Whole look timing: view ${view}, ${name}, ${which}: 60.0 frames a second (game 3.00 ms, draw 16.60 ms, graphics chip ${chip.toFixed(2)} ms), 60 frames timed` +
    (rhi === undefined ? '\n' : `; RHI thread ${rhi.toFixed(2)} ms, ${calls} draw calls\n`);
  const run = (log: string, ...more: string[]) => {
    const file = join(mkdtempSync(join(tmpdir(), 'held-')), 'made.log');
    writeFileSync(file, log);
    const done = spawnSync('python3', ['-I', tool, file, ...more], { encoding: 'utf8' });
    return { status: done.status, lines: (done.stdout as string).split('\n'), err: done.stderr as string };
  };
  // (a hold just before midnight, let go after it: the clock runs on)
  const day = 86400;
  const log =
    window(day - 40, 1, 'base', 50, 30, 9, 3000) + // (too long before the hold)
    window(day - 19, 2, 'base', 40, 24, 6, 2400) +
    window(day - 16, 3, 'lean', 44, 22, 4, 2000) +
    window(day - 13, 4, 'base', 42, 22, 5, 2200) +
    `${stamp(day - 10)}Whole look timing: view 1 held, 100 s after the field was laid (the battle paused): a still under each of the 2 settings into /x\n` +
    read(day - 8.5, 1, 'base', 'held still', 15, 2, 2290) +
    `${stamp(day - 8.5)}Whole look timing: view 1, base: still /x/held-1-base.png\n` +
    read(day - 7, 1, 'base', 'held still again', 15.4, 2.2, 2290) +
    read(day - 5.5, 1, 'lean', 'held still', 14, 1, 1990) +
    read(day - 4, 1, 'lean', 'held still again', 14.2, 1, 1990) +
    `${stamp(day - 4)}Whole look timing: view 1 let go, the battle on\n` +
    window(1, 5, 'base', 44, 23, 7, 2600).replace(/\[2026\.12\.26-/g, '[2026.12.27-') +
    window(4, 6, 'lean', 46, 21, 4, 2000).replace(/\[2026\.12\.26-/g, '[2026.12.27-') +
    window(40, 7, 'base', 60, 14, 1.6, 1500).replace(/\[2026\.12\.26-/g, '[2026.12.27-'); // (too long after it)
  const cells = (line: string): number[] => line.replace(/\|/g, ' ').trim().split(/\s+/).slice(1).map(Number);

  it('takes each setting\'s windows on both sides of the hold and no others', () => {
    const out = run(log);
    expect(out.err).toBe('');
    expect(out.status).toBe(0);
    expect(out.lines[0]).toBe('view 1, held 100 s after the field was laid; moving: the windows timed in the 10 s before it and the 10 s after it was let go');
    const base = out.lines.find((line) => line.startsWith('  base '));
    const lean = out.lines.find((line) => line.startsWith('  lean '));
    // (windows 2, 4 and 5 for the baseline: n, moving fps chip RHI calls, held, held again, saved chip and RHI)
    expect(cells(base!)).toEqual([3, 42.0, 23.0, 6.0, 2400, 60.0, 15.0, 2.0, 2290, 60.0, 15.4, 2.2, 2290, 7.8, 3.9]);
    expect(cells(lean!)).toEqual([2, 45.0, 21.5, 4.0, 2000, 60.0, 14.0, 1.0, 1990, 60.0, 14.2, 1.0, 1990, 7.4, 3.0]);
  });

  it('widens or narrows its reach when asked', () => {
    // (a window's line is written as it ends, so the reach after the hold is one window's length longer)
    expect(cells(run(log, '--near=40').lines.find((line) => line.startsWith('  base '))!)[0]).toBe(4);
    expect(cells(run(log, '--near=45').lines.find((line) => line.startsWith('  base '))!)[0]).toBe(5);
    expect(cells(run(log, '--near=5').lines.find((line) => line.startsWith('  base '))!)[0]).toBe(2);
  });

  it('reads a game without the RHI thread\'s figures, a hold never let go, and says so of a log with no hold', () => {
    const older =
      window(86, 1, 'base', 40, 24) +
      `${stamp(90)}Whole look timing: view 1 held, 100 s after the field was laid (the battle paused): a still under each of the 1 settings into /x\n` +
      read(92, 1, 'base', 'held still', 15);
    const out = run(older);
    expect(out.status).toBe(0);
    expect(out.lines[0]).toContain('(never let go in this log: before it only)');
    const row = out.lines.find((line) => line.startsWith('  base '))!;
    expect(row.replace(/\|/g, ' ').trim().split(/\s+/)).toEqual(['base', '1', '40.0', '24.0', '-', '-', '60.0', '15.0', '-', '-', '-', '-', '-', '-', '9.0', '-']);
    const none = run(window(86, 1, 'base', 40, 24));
    expect(none.status).toBe(1);
    expect(none.lines[0]).toContain('no held view in this log');
    // (a hold with no reading at all: the game older than the held timing)
    const bare = run(`${stamp(90)}Whole look timing: view 1 held, 100 s after the field was laid (the battle paused): a still under each of the 1 settings into /x\n`);
    expect(bare.status).toBe(0);
    expect(bare.lines.join('\n')).toContain('no held reading in this log');
  });
});

describe('the night\'s summary prints the table', () => {
  it('for both pieces that hold a view, from the reader beside the script or in the Mac\'s tool folder', () => {
    expect(night).toMatch(/\nheldtable\(\) \{ local b; b="\$\(dirname "\$0"\)\/held\.py"; \[ -e "\$b" \] \|\| b="\$D\/tool\/held\.py"; \[ -e "\$1" \] \|\| return 0\n\s*if \[ -e "\$b" \]; then python3 -I "\$b" "\$1" \| cut -c1-\d+ \| head -\d+; else echo "[^"]*no held\.py[^"]*"; fi; \}\n/);
    const hold = night.slice(night.indexOf('  speed-hold60-vin) '), night.indexOf('  speed-lean-gen) '));
    expect(hold).toMatch(/-TheaterLookTimeHold=100,140 [^\n]*\n[^\n]*\| head -18; heldtable "\$O\/\$n\.log";;\n$/);
    const leaves = night.slice(night.indexOf('  speed-leaves-vin) '), night.indexOf('  speed-leaves-off|speed-leaves-on) '));
    expect(leaves).toMatch(/-TheaterLookTimeHold=100,140 [^\n]*\n[^\n]*\| head -18; heldtable "\$O\/\$n\.log"\n\s*else out /);
    expect(night.match(/heldtable "/g)).toHaveLength(2);
    // (the table's rows are not cut short by the summary)
    const cut = Number(night.match(/python3 -I "\$b" "\$1" \| cut -c1-(\d+)/)![1]);
    expect(cut).toBeGreaterThanOrEqual(130);
  });
});
