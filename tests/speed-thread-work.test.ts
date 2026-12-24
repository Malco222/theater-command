// The speed log's line of what each of the game's own threads had of a core (the 3D game, on a Mac): it tells a drawing
// thread that works from one that waits for the graphics chip. It measures and changes nothing; held here: written with the
// log alone, counted from the last window, what the system lends given back, and the reader reads the line as written.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const speed = readFileSync('unreal/TheaterCommand/Source/TheaterCommand/Campaign/TheaterSpeed.cpp', 'utf8');
const reader = readFileSync('unreal/TheaterCommand/Tools/speed_night/viewbill.py', 'utf8');
const body = (from: string): string => {
  const a = speed.indexOf(from);
  expect(a, from).toBeGreaterThan(-1);
  return speed.slice(a, speed.indexOf('\n\t}\n', a));
};
const read = body('static TArray<FThreadReading> ReadThreads()');

describe('the speed log\'s line of its threads\' work', () => {
  it('asks the system on a Mac alone, and gives back every thread and the list it was lent', () => {
    expect(read.indexOf('#if PLATFORM_MAC')).toBeLessThan(read.indexOf('task_threads('));
    expect(read.indexOf('#endif')).toBeGreaterThan(read.indexOf('vm_deallocate('));
    const loop = read.slice(read.indexOf('for (mach_msg_type_number_t K'), read.indexOf('vm_deallocate('));
    expect(loop).toContain('mach_port_deallocate(mach_task_self(), Threads[K]);');
    expect(loop).not.toMatch(/\b(continue|break|return)\b/);
  });

  it('counts from the window before, and begins afresh when the log was off', () => {
    expect(body('static FString ThreadsLine(')).toContain('Was = MoveTemp(Now);');
    expect(speed).toMatch(/MachineWas = FMachineReading\(\);\s*ThreadsWas\.Reset\(\);/);
    expect(speed.match(/ThreadsLine\(ThreadsWas, Frames\)/g)).toHaveLength(1);
  });

  it('is read by the night\'s reader in the words it is written in', () => {
    const words = 'Speed: its threads at work, ms of a core a frame, their waiting left out: ';
    expect(speed).toContain(`TEXT("${words}%s")`);
    expect(reader).toContain(words);
  });
});
