// The Mac's own state round a speed flight (the Mac's speed list, night-speed.sh's "fly").
// A flight's frames are the game's and the Mac's together. On 24 December the test Mac flew with about 1 GB of its
// disk free: from then on Unreal's local cache store (ZenLocal) refused every write, 1,072 lines of "Insufficient
// Storage (507)" in one four-minute flight's log (19:15Z) against none in a flight of 16:59Z, and macOS has little room
// left for swap. Two flights are only to be set beside each other when the Mac was in the same state for both, so every
// flight says after itself: the room on the disk, the swap in use before and after, the cache store's refusals.
// Held here: every flight goes through "fly", which reads the swap before the launch and says the state after it, with
// the flight's own code handed back; the line as it reads on a Mac, and on a machine without macOS's sysctl.
// @ts-ignore (node's own modules: the test reads the script from the tree and runs its two small functions)
import { spawnSync } from 'node:child_process';
// @ts-ignore
import { chmodSync, mkdirSync, mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
// @ts-ignore
import { tmpdir } from 'node:os';
// @ts-ignore
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

const night: string = readFileSync('unreal/TheaterCommand/Tools/speed_night/night-speed.sh', 'utf8');
const lines: string[] = night.split('\n');
const from = lines.findIndex((l: string) => l.startsWith('swapped() {'));
const fly = lines.findIndex((l: string) => l.startsWith('fly() {'));

/** The script's own swapped() and state(), run in a scratch folder; a sysctl of the test's own on the PATH or none. */
function said(sysctl: string | null, log: string | null): string {
  const dir = mkdtempSync(join(tmpdir(), 'macstate-'));
  mkdirSync(join(dir, 'logs'));
  mkdirSync(join(dir, 'bin'));
  if (log !== null) writeFileSync(join(dir, 'logs', 'speed-x.log'), log);
  // (a sysctl that fails, as on a machine that has no such name, when none is given)
  writeFileSync(join(dir, 'bin', 'sysctl'), sysctl === null ? '#!/bin/sh\nexit 1\n' : `#!/bin/sh\necho '${sysctl}'\n`);
  chmodSync(join(dir, 'bin', 'sysctl'), 0o755);
  const own = lines.slice(from, fly).join('\n');
  const script = `D='${dir}'; HOME='${dir}'; PATH='${dir}/bin':"$PATH"\n${own}\nwas=$(swapped); state speed-x "$was"\n`;
  const run = spawnSync('bash', ['-c', script], { encoding: 'utf8' });
  expect(run.status).toBe(0);
  return run.stdout;
}

describe('the Mac\'s own state round a speed flight', () => {
  it('every flight reads the swap before its launch and says the state after it, with the launch\'s own code', () => {
    expect(from).toBeGreaterThan(0);
    expect(fly).toBe(from + 4);
    expect(lines[from + 1].startsWith('state() {')).toBe(true);
    const end = lines.findIndex((l: string, k: number) => k > fly && l.endsWith('state "$n" "$s0"; return $c; }'));
    expect(end - fly).toBeLessThanOrEqual(7);
    const body = lines.slice(fly, end + 1).join('\n');
    // (the swap is read before the launch's words are run, the state said after them, and the launch's code is kept)
    expect(body.indexOf('s0=$(swapped)')).toBeGreaterThan(0);
    expect(body.indexOf('s0=$(swapped)')).toBeLessThan(body.indexOf('"${w[@]}"; c=$?'));
    expect(body.indexOf('"${w[@]}"; c=$?')).toBeLessThan(body.indexOf('state "$n" "$s0"; return $c; }'));
    // (since 25 December a flight can have the memory watcher beside it: begun before the launch's words, stopped by its own number straight after them)
    expect(body.indexOf('& wp=$!; fi')).toBeGreaterThan(body.indexOf('s0=$(swapped)'));
    expect(body.indexOf('& wp=$!; fi')).toBeLessThan(body.indexOf('"${w[@]}"; c=$?'));
    expect(body.indexOf('kill "$wp" 2>/dev/null; wait "$wp" 2>/dev/null')).toBeGreaterThan(body.indexOf('"${w[@]}"; c=$?'));
    expect(body.indexOf('kill "$wp" 2>/dev/null; wait "$wp" 2>/dev/null')).toBeLessThan(body.indexOf('state "$n" "$s0"; return $c; }'));
    // (no piece launches the game past "fly": each launch of timed.sh or run.sh stands behind it)
    const past = lines.filter((l: string) => /"\$D\/tool\/(timed|run)\.sh"/.test(l) && !/\bfly "\$D\/tool\/(timed|run)\.sh"/.test(l));
    expect(past).toEqual([]);
    expect(lines.filter((l: string) => /\bfly "\$D\/tool\/(timed|run)\.sh"/.test(l)).length).toBeGreaterThanOrEqual(9);
  });

  it('the line on a Mac: room, swap before and after, the cache store\'s refusals counted from the flight\'s log', () => {
    const refused = '[2026.12.24-19.17.11:689][732]LogDerivedDataCache: Display: ZenLocal: Error response received from PutCacheRecords RPC: from POST http://[::1]:8558/z$/$rpc -> Insufficient Storage (507). "Payload (application/octet-stream): 0 bytes"\n';
    const out = said('total = 2048.00M  used = 1024.50M  free = 1023.50M  (encrypted)', `a line\n${refused}another\n${refused}${refused}`);
    expect(out).toMatch(/^ {4}speed-x: the Mac: \d+ MB free on the disk, swap in use 1024\.50M before and 1024\.50M after, the engine's cache store refused 3 writes\n$/);
  });

  it('no refusals in a clean log, and question marks where the machine has no such sysctl or the flight left no log', () => {
    expect(said('total = 0.00M  used = 0.00M  free = 0.00M  (encrypted)', 'a clean log\n')).toMatch(/swap in use 0\.00M before and 0\.00M after, the engine's cache store refused 0 writes\n$/);
    expect(said(null, null)).toMatch(/MB free on the disk, swap in use \? before and \? after, the engine's cache store refused 0 writes\n$/);
  });
});
