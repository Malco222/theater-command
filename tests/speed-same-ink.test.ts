// The paints that a land battle's picture is mostly made of, the ground's (Battle/LandRowsChip.inl), that of houses, garden walls and
// ruins (Battle/LandWallInk.inl) and the water's (Battle/LandRiverInk.inl), and the sea's light on the ships' steel
// (Battle/ShipSeaInk.inl) work out at a point only what shows there: no rows where no crop stands, no drops' rings too far off to be
// seen, no slates on a wall of plaster, nothing looked for to mirror where nothing stands, no wet up at a mast's head. It is stepped
// over behind an "if" that asks for the very case in which it comes to nothing, so the picture is the same; Tools/land_field's
// same_ground.sh, same_wall.sh and same_river.sh and Tools/ship_plate/same_sea.sh lay an older text beside the one in the tree and say
// so. Held here is what a point costs: whoever adds to a look adds it behind its own "if", or raises the figure knowingly.
// @ts-ignore (node's own module: the test runs a tool of the 3D game's from the tree)
import { spawnSync } from 'node:child_process';
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const project = 'unreal/TheaterCommand';
const battle = `${project}/Source/TheaterCommand/Battle`;
const rows = readFileSync(`${battle}/LandRowsChip.inl`, 'utf8');
const walls = readFileSync(`${battle}/LandWallInk.inl`, 'utf8');
const content = readFileSync(`${project}/Tools/build_content.py`, 'utf8');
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
  it.runIf(compiler)('on the ground: rows only where rows are, rain only where it can be seen', () => {
    // (the ground, its rows, the rain on it, each on the whole over near and far; and all three at 2 cm a pixel)
    const cost = table('land_field/same_ground.sh', 'LandRowsChip.inl', />\s*(\d+)/g);
    expect(cost.size).toBeGreaterThan(15);
    for (const bare of ['short grass', 'a street', 'a lane', 'desert']) expect(cost.get(bare)?.[1], bare).toBeLessThan(120);
    for (const [ground, [, , rain]] of cost) expect(rain, ground).toBeLessThan(1000);
    expect(cost.get('short grass')?.[3]).toBeLessThan(950);
    // (clods, and a street's grit, only where a point of the screen can hold one)
    expect(cost.get('ploughed land')?.[0]).toBeLessThan(340);
    for (const [ground, [, , , all]] of cost) expect(all, ground).toBeLessThan(1700);
  }, 60000);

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

  it.runIf(compiler)('on water: nothing looked for to mirror where nothing stands', () => {
    // (sums and pictures a point, seen flat along the water, from a hill and from high up. The mirror alone is 18 steps, each a picture)
    const sums = table('land_field/same_river.sh', 'LandRiverInk.inl', />\s*(\d+),\s+[\d.]+/g);
    const pictures = table('land_field/same_river.sh', 'LandRiverInk.inl', />\s*\d+,\s+([\d.]+)/g);
    expect(sums.size).toBe(6);
    expect(Math.max(...(pictures.get('nothing on it at all') ?? [99]))).toBeLessThanOrEqual(9.5);
    expect(Math.max(...(pictures.get('rice, trees far apart') ?? [99]))).toBeLessThan(14);
    for (const [land, [, hill, high]] of sums) {
      expect(hill, land).toBeLessThan(1150);
      expect(high, land).toBeLessThan(900);
    }
  }, 60000);

  it.runIf(compiler)('on a ship: how wet she is near her waterline, and not up to her masts', () => {
    const cost = table('ship_plate/same_sea.sh', 'ShipSeaInk.inl', />\s*(\d+)/g);
    expect(cost.get('how wet she is')?.[0]).toBeLessThan(120);
    expect(cost.get('the sun the water throws at her')?.[0]).toBeLessThan(220);
    expect(cost.size).toBe(3);
  }, 60000);

  it('and the ground reads the picture of rows only where the text asks for it', () => {
    expect(rows).toMatch(/float Rowed\(float4 Near\)/);
    const glue = content.slice(content.indexOf('def _land_ground_text'), content.indexOf('\ndef ', content.indexOf('def _land_ground_text') + 10));
    expect(glue).toMatch(/else if \(Lr\.Rowed\(LrNear\) > 0\.5f\)/);
    // (a picture read behind an "if" is told its own slopes: the chip cannot take them there from the points beside it)
    for (const text of [rows, walls, glue]) expect(text.replace(/\/\/[^\n]*/g, '')).not.toMatch(/\.Sample\(/);
  });
});
