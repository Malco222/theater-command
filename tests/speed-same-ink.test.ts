// The paint of houses, garden walls and ruins in a land battle (Battle/LandWallInk.inl) and the sea's light on the ships' steel
// (Battle/ShipSeaInk.inl) work out at a point only what shows there: no slates on a wall of plaster, no wet up at a mast's head. It is
// stepped over behind an "if" that asks for the very case in which it comes to nothing, so the picture is the same;
// Tools/land_field/same_wall.sh and Tools/ship_plate/same_sea.sh lay an older text beside the one in the tree and say so. Held here is
// what a point costs: whoever adds to a look adds it behind its own "if", or raises the figure knowingly.
// @ts-ignore (node's own module: the test runs a tool of the 3D game's from the tree)
import { spawnSync } from 'node:child_process';
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const project = 'unreal/TheaterCommand';
const battle = `${project}/Source/TheaterCommand/Battle`;
const walls = readFileSync(`${battle}/LandWallInk.inl`, 'utf8');
const ship = readFileSync(`${battle}/ShipSeaInk.inl`, 'utf8');
const compiler = spawnSync('g++', ['--version']).status === 0;
/** The tool's table with the tree's own text on both sides: what a point costs, by what lies there. */
const table = (tool: string, ink: string, numbers: RegExp): Map<string, number[]> => {
  const ran = spawnSync('bash', [`${project}/Tools/${tool}`, `${battle}/${ink}`, '4000'], { encoding: 'utf8' });
  expect(ran.stdout + ran.stderr).toMatch(/\d+ checks, 0 failed; (100\.0|\d+ of 100 points that show are wet, and every number is the same)/);
  const found = new Map<string, number[]>();
  for (const line of (ran.stdout as string).split('\n')) {
    const said = /^ {2}(\S.*?) {2,}(\d.*>.*)$/.exec(line);
    if (said) found.set(said[1], [...said[2].matchAll(numbers)].map((m) => Number(m[1])));
  }
  return found;
};

describe('the paint of a battle works out what shows', () => {
  it.runIf(compiler)("on a wall: what it is made of, and not the other kinds'", () => {
    const sums = table('land_field/same_wall.sh', 'LandWallInk.inl', />\s*(\d+), [\d.]+/g);
    const pictures = table('land_field/same_wall.sh', 'LandWallInk.inl', />\s*\d+, ([\d.]+)/g);
    expect(sums.size).toBe(20);
    for (const [kind, [near, far, wet]] of sums) {
      const heap = kind === 'rubble' || kind === 'ash and dust';
      expect(far, `${kind}, far off`).toBeLessThan(750);
      if (!heap) expect(Math.max(near, wet), kind).toBeLessThan(800);
    }
    for (const [kind, [near]] of pictures) expect(near, kind).toBeLessThanOrEqual(['fieldstones', 'squared blocks', 'charred wood', 'lime render'].includes(kind) ? 4.3 : kind === 'rubble' || kind === 'ash and dust' ? 6 : 3);
    expect(sums.get('nothing said')?.[0]).toBeLessThan(40);
  }, 60000);

  it.runIf(compiler)('on a ship: how wet she is near her waterline, and not up to her masts', () => {
    const cost = table('ship_plate/same_sea.sh', 'ShipSeaInk.inl', />\s*(\d+)/g);
    expect(cost.get('how wet she is')?.[0]).toBeLessThan(120);
    expect(cost.get('the sun the water throws at her')?.[0]).toBeLessThan(220);
    expect(cost.size).toBe(3);
  }, 60000);

  it('and a picture read behind an "if" is told its own slopes', () => {
    // (the chip cannot take them there from the points beside it)
    for (const text of [walls, ship]) expect(text.replace(/\/\/[^\n]*/g, '')).not.toMatch(/\.Sample\(/);
  });
});
