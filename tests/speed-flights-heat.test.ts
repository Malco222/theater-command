// Whether two timed flights may be set side by side (speed thread, 25 December 2026). In the night of 24 to 25 December
// the Bremen raid ran 59.4 frames a second in one flight and 57.0 in another that carried a newer look. Both began at
// heat 0; the first never passed heat 1, the second was at heat 2 in half of its five-second windows, where the game
// thread waits twice as long for the effects kit's worker. Tools/speed_night/flights.py reads the heat of every window
// from the speed log and says in capitals when a pair cannot give a look's price. Held here on logs of the test's own.
// @ts-ignore (node's own modules: the test writes two small logs and runs the reader on them)
import { spawnSync } from 'node:child_process';
// @ts-ignore
import { mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

const reader = 'unreal/TheaterCommand/Tools/speed_night/flights.py';
const speed: string = readFileSync('unreal/TheaterCommand/Source/TheaterCommand/Campaign/TheaterSpeed.cpp', 'utf8');

/** One five-second window as the speed log writes it: the frames a second, the heat's step, the effects kit's ms. */
function window(at: number, fps: number, heat: number, kit: number): string {
  const stamp = `[2026.12.27-01.0${Math.floor(at / 60)}.${String(at % 60).padStart(2, '0')}:000][ 10]LogTheater: Display: `;
  const word = ['nominal', 'moderate', 'heavy', 'trapping', 'sleeping'][heat];
  return `${stamp}Speed: 5.0 s, ${fps.toFixed(1)} frames a second (worst frame 40.0 ms; 2 of 300 over 33 ms, 0 of those beside the step player's look); `
    + `game ${(4 + kit).toFixed(1)} ms, draw 17.0 ms, graphics chip 13.0 ms\n`
    + `${stamp}Speed: the machine: heat ${word} (${heat} of 4); of its 8 cores the game kept 1.7 busy and other programs 0.2\n`
    + `${stamp}Speed: ms a frame (jobs inside others are counted in both): EffectsKitOnWorker ${kit.toFixed(2)} (worst 9.0), PlayerTick 1.00 (worst 2.0)\n`;
}
/** A flight of twelve windows whose heat is given window by window. */
function flight(heats: number[]): string {
  return heats.map((heat: number, k: number) => window(5 * (k + 1), heat >= 2 ? 56 : 59.4, heat, heat >= 2 ? 4 : 2)).join('');
}
function read(logs: Record<string, string>): string {
  const dir = mkdtempSync(join(tmpdir(), 'flights-'));
  const paths: string[] = Object.keys(logs).map((name: string) => {
    writeFileSync(join(dir, `${name}.log`), logs[name]);
    return join(dir, `${name}.log`);
  });
  const run = spawnSync('python3', ['-I', reader, ...paths], { encoding: 'utf8' });
  expect(run.status).toBe(0);
  return run.stdout;
}
const cool: number[] = [0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1];
const hot: number[] = [0, 0, 1, 1, 2, 2, 2, 2, 2, 2, 2, 2];

describe('flights.py, the heat through a whole flight', () => {
  it('reads the lines as the game writes them', () => {
    expect(speed).toContain('TEXT("Speed: the machine: heat %s; of its %d cores');
    expect(speed).toContain('FString::Printf(TEXT("%s (%d of 4)"), HeatNames[Heat], Heat)');
    expect(speed).toMatch(/Speed: %\.1f s, %\.1f frames a second \(worst frame %\.1f ms; %d of %d over 33 ms/);
  });

  it('says each flight\'s frames a second and its heat stretch by stretch', () => {
    const said = read({ 'raid-early': flight(cool) });
    expect(said).toContain('raid-early');
    expect(said).toContain(' 12 windows: 59.4 frames a second in the middle, 59.4 in the slowest tenth; game 6.0, draw 17.0, chip 13.0 ms; 24 of 3600 frames over 33 ms; '
      + 'heat 0 for 40 s, then 1 for 20 s');
    expect(read({ 'raid-cold': flight([0, 0, 0, 0]) })).toContain('heat 0 throughout');
    // (one flight alone is never called a pair)
    expect(said).not.toContain('SIDE BY SIDE');
  });

  it('refuses a pair where one flight heated further than the other, and names the job that grew', () => {
    const said = read({ 'raid-early': flight(cool), 'raid-late': flight(hot) });
    expect(said).toContain('NOT TO BE SET SIDE BY SIDE FOR A LOOK\'S PRICE: raid-early was at heat 2 or above in 0% of its windows, raid-late in 67%. '
      + 'Fly the pair again, each after the same rest');
    expect(said).toContain('The game thread\'s jobs that differ most, ms a frame over the windows');
    expect(said).toMatch(/ {2}EffectsKitOnWorker +2\.00 +3\.33 +\+1\.33/);
    expect(said).not.toContain('can be set side by side');
  });

  it('lets a pair stand that ran at the same heat all the way through', () => {
    const said = read({ 'raid-one': flight(cool), 'raid-two': flight(cool) });
    expect(said).toContain('raid-one and raid-two ran at the same heat all the way through: the pair can be set side by side');
    expect(said).not.toContain('NOT TO BE SET');
    // (the same top step, but one flight spent far longer on it: no pair either)
    const long = read({ 'raid-one': flight(cool), 'raid-three': flight([0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1]) });
    expect(long).toContain('NOT TO BE SET SIDE BY SIDE FOR A LOOK\'S PRICE: raid-one was at heat 1 or above in 33% of its windows, raid-three in 92%');
  });

  it('says so of a log without the speed log\'s windows, and only reads', () => {
    expect(read({ empty: 'LogInit: nothing of the kind\n' })).toContain('no window of the speed log in it');
    const text: string = readFileSync(reader, 'utf8');
    expect(text).not.toMatch(/\bos\.(remove|unlink|rename|system)\b|subprocess|shutil|open\([^)]*["']w/);
  });
});
