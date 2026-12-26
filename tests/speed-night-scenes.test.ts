// The battles the Mac's speed flights are fought from, one small file each, lie beside the night's script (26 December
// 2026). A dry run of the list for the nights after Saturday's update showed three flights that would have left
// themselves out on the Mac, the rice battle and both of the torn snow, had nobody carried their files over by hand.
// Held here: that every file the script asks for by name lies there, and that the script puts in place only what is
// missing.
// @ts-ignore (node's own modules: the test reads the scripts and runs one function of theirs)
import { spawnSync } from 'node:child_process';
// @ts-ignore (as above)
import { existsSync, mkdirSync, mkdtempSync, readFileSync, readdirSync, rmSync, writeFileSync } from 'node:fs';
// @ts-ignore (as above)
import { tmpdir } from 'node:os';
// @ts-ignore (as above)
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

const tools = 'unreal/TheaterCommand/Tools/speed_night';
const night: string = readFileSync(`${tools}/night-speed.sh`, 'utf8');

describe('the battles of the night\'s flights', () => {
  it('lie beside the script, every one it asks for, each a ticket the game can open', () => {
    const asked = new Set([...night.matchAll(/\$S\/([\w-]+\.json)/g)].map((m) => m[1]!));
    asked.add(/^BLADESTICKET="([\w-]+\.json)"/m.exec(night)![1]!);
    expect(asked.size).toBeGreaterThanOrEqual(4);
    for (const name of asked) {
      expect(existsSync(`${tools}/scenes/${name}`), name).toBe(true);
      expect(JSON.parse(readFileSync(`${tools}/scenes/${name}`, 'utf8')).ticket, name).toBeDefined();
    }
    expect(readFileSync(`${tools}/scenes/orel-january.json`, 'utf8')).toContain('"January 1943"'); // (made April of by speed-snowthaw-orel)
  });

  it('are put into the night\'s folder where they are missing, and one that is there stays', () => {
    const at = night.indexOf('\nscenes() {') + 1;
    expect(at).toBeGreaterThan(night.indexOf('night-lib.sh"\n'));
    expect(night.slice(at)).toMatch(/^scenes\(\) \{.*\}\nscenes\n/);
    const folder = mkdtempSync(join(tmpdir(), 'scenes-'));
    try {
      mkdirSync(join(folder, 'beside/scenes'), { recursive: true });
      mkdirSync(join(folder, 'the tree/speed_night/scenes'), { recursive: true });
      writeFileSync(join(folder, 'beside/scenes/one.json'), 'beside');
      writeFileSync(join(folder, 'beside/scenes/two.json'), 'beside');
      writeFileSync(join(folder, 'the tree/speed_night/scenes/two.json'), 'tree');
      writeFileSync(join(folder, 'the tree/speed_night/scenes/three.json'), 'tree');
      mkdirSync(join(folder, 'a night/scenes'), { recursive: true });
      writeFileSync(join(folder, 'a night/scenes/one.json'), 'there before');
      writeFileSync(join(folder, 'beside/fn.sh'), `S="${folder}/a night/scenes"; T="${folder}/the tree"\n${night.slice(at, night.indexOf('\nscenes\n', at))}\nscenes\n`);
      expect(spawnSync('bash', [join(folder, 'beside/fn.sh')], { encoding: 'utf8' }).stderr).toBe('');
      const laid = Object.fromEntries((readdirSync(join(folder, 'a night/scenes')) as string[]).sort().map((name) => [name, readFileSync(join(folder, 'a night/scenes', name), 'utf8')]));
      expect(laid).toEqual({ 'one.json': 'there before', 'three.json': 'tree', 'two.json': 'beside' });
    } finally {
      rmSync(folder, { recursive: true });
    }
  });
});
