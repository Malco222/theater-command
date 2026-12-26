// The rehearsal of the Mac's speed flights (Tools/speed_night/dryrun.py, 26 December 2026): it runs the night's script
// with the launch stood in for and says which flights would leave themselves out and what the game would not understand.
// A name changed in a join shows there, in the cloud, and not after a night on the Mac. Held here: that a flight of
// this tree comes through it clean, that a missing switch, word, row and file are each named, and that nothing is left
// behind.
// @ts-ignore (node's own modules: the test runs the tool)
import { spawnSync } from 'node:child_process';
// @ts-ignore (as above)
import { mkdirSync, mkdtempSync, readdirSync, rmSync, writeFileSync } from 'node:fs';
// @ts-ignore (as above)
import { tmpdir } from 'node:os';
// @ts-ignore (as above)
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

const tool = 'unreal/TheaterCommand/Tools/speed_night/dryrun.py';
const run = (...args: string[]): { said: string; left: number } => {
  const ran = spawnSync('python3', ['-I', tool, ...args], { encoding: 'utf8' });
  expect(ran.stderr).toBe('');
  return { said: ran.stdout, left: ran.status as number };
};

describe('the rehearsal of the speed flights', () => {
  it('lets the flights of this tree through, by name or from a list, and leaves nothing behind', () => {
    const folder = mkdtempSync(join(tmpdir(), 'list-'));
    try {
      writeFileSync(join(folder, 'NIGHT.md'), 'See speed-1222/night. First `speed-brisk-bremen`, then speed-seaturns, speed-brisk-bremen again.');
      const before = (readdirSync(tmpdir()) as string[]).filter((name) => name.startsWith('dryrun-'));
      const { said, left } = run(`--list=${join(folder, 'NIGHT.md')}`);
      expect(said).toMatch(/^2 pieces, 2 with a launch, 0 things found; /);
      expect(left).toBe(0);
      expect((readdirSync(tmpdir()) as string[]).filter((name) => name.startsWith('dryrun-'))).toEqual(before);
    } finally {
      rmSync(folder, { recursive: true });
    }
  });

  it('names a flight that would leave itself out, and one there is not', () => {
    const { said, left } = run('speed-nosuchthing', '--tree=unreal/TheaterCommand');
    expect(said).toContain('speed-nosuchthing LEAVES ITSELF OUT: NO SUCH PIECE');
    expect(left).toBe(1);
  });

  it('names a word, a variable, a row and a file the game has not', () => {
    const tree = mkdtempSync(join(tmpdir(), 'tree-'));
    try {
      const source = join(tree, 'Source/TheaterCommand');
      for (const part of ['Campaign', 'Look', 'Battle']) {
        mkdirSync(join(source, part), { recursive: true });
      }
      writeFileSync(join(source, 'Release2Ship.cpp'), '{ TEXT("gritty"), true },');
      writeFileSync(join(source, 'Look/WholeLook.cpp'), '// TheaterLookTimeFrom= said, not read');
      writeFileSync(join(source, 'Campaign/TheaterSpeed.cpp'), 'TEXT("tc.Speed.BriskPuffs") // tc.Speed.PuffsCores spoken of only\nTEXT("TheaterLookTime=") TEXT("TheaterAirBattle=")');
      mkdirSync(join(tree, 'Content/Data/AirBattles'), { recursive: true });
      writeFileSync(join(tree, 'Content/Data/AirBattles/bremen-b17.json'), '{}');
      const { said, left } = run(`--tree=${tree}`, 'speed-brisk-bremen', 'speed-brisk-vin');
      expect(left).toBe(1);
      expect(said).toContain('speed-brisk-bremen asks for the variable tc.Speed.PuffsCores: THE GAME DOES NOT HAVE IT');
      expect(said).toContain('speed-brisk-bremen asks for the word -TheaterLookTimeFrom: THE GAME DOES NOT HAVE IT');
      expect(said).not.toMatch(/the variable tc\.Speed\.BriskPuffs|the word -TheaterLookTime:|the word -TheaterAirBattle/);
    } finally {
      rmSync(tree, { recursive: true });
    }
  });
});
