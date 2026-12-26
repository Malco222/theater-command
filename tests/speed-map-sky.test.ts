// The weather over the 3D game's campaign map (Campaign/MapSkyInk.inl, laid by Tools/build_content.py's sky_over on the land, the
// sea, the woods, the towns and what stands about them): cloud, lid, mist, puffs and rain are worked out at a point only where there
// are any. Each stands behind an "if" that asks for the very case in which it comes to nothing, so the picture is that of the nodes it
// took the place of, which Tools/map_sky/same_sky.py lays beside it, material by material. Held here is that answer and what a point
// costs: whoever adds to the weather adds it behind its own "if", or raises the figure knowingly.
// @ts-ignore (node's own module: the test runs a tool of the 3D game's from the tree)
import { spawnSync } from 'node:child_process';
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const project = 'unreal/TheaterCommand';
const ink = readFileSync(`${project}/Source/TheaterCommand/Campaign/MapSkyInk.inl`, 'utf8');
const actor = readFileSync(`${project}/Source/TheaterCommand/Campaign/CampaignMapActor.cpp`, 'utf8');
const content = readFileSync(`${project}/Tools/build_content.py`, 'utf8');
const tools = spawnSync('g++', ['--version']).status === 0 && spawnSync('python3', ['-c', 'import numpy']).status === 0;

describe("the campaign map's weather is worked out where there is weather", () => {
  it.runIf(tools)('with the picture of the nodes before it, and next to nothing under a clear sky', () => {
    const ran = spawnSync('python3', ['-I', '-B', `${project}/Tools/map_sky/same_sky.py`, '1024'], { encoding: 'utf8' });
    expect(ran.stdout + ran.stderr).toMatch(/same_sky: \d+ checks, 0 failed/);
    expect([...(ran.stdout as string).matchAll(/at most (\S+) apart from the nodes/g)].length).toBe(14);
    const cost = new Map<string, number[]>();
    for (const [, where, sums, pictures] of (ran.stdout as string).matchAll(/^ {4}(\S.*?) {2,}([\d.]+) sums ([\d.]+) pictures$/gm)) cost.set(where.replace(/ +/g, ' '), [Number(sums), Number(pictures)]);
    expect(cost.size).toBe(14);
    for (const where of ['ground and sea', 'woods and towns']) {
      for (const clear of ['a clear sky', 'the sky view: clear']) {
        expect(cost.get(`${where} ${clear}`)?.[0], where).toBeLessThanOrEqual(14);
        expect(cost.get(`${where} ${clear}`)?.[1], where).toBe(0);
      }
      expect(cost.get(`${where} in cloud`)?.[0], where).toBeLessThan(65);
      expect(cost.get(`${where} in cloud`)?.[1], where).toBe(1);
    }
    expect(cost.get('ground and sea a closed sky')?.[1]).toBe(2);
    expect(cost.get('woods and towns a closed sky')?.[1]).toBe(0);
  }, 60000);

  it('reads its picture by slopes taken outside, and asks the chip to step over what is left out', () => {
    const text = ink.replace(/\/\/[^\n]*/g, '').replace(/\/\*[\s\S]*?\*\//g, '');
    expect(text).not.toMatch(/\.Sample\(|ddx|ddy/);
    expect(text.match(/\bif \(/g)?.length).toBe(text.match(/SK_BRANCH if \(/g)?.length);
    expect(text.match(/LT_READ\(/g)?.length).toBe(2);
  });

  it('is told every number of the weather by the names the game knows', () => {
    const asked = [...actor.matchAll(/Each->Set(?:Scalar|Vector|Texture)ParameterValue\(TEXT\("((?:Sky|Rain|Weather)\w*)"\)/g)].map((m) => m[1]);
    expect(new Set(asked).size).toBeGreaterThan(15);
    const laid = content.slice(content.indexOf('\nSKY_NUMBERS = {'), content.indexOf('\ndef sky_in_nodes('));
    for (const name of asked) expect(laid, name).toContain(`"${name}"`);
  });
});
