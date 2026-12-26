// The grass's and the corn's cards drawn in to their blades (the 3D game's land battles; waste, 26 December 2026). A
// clump of the thick grass is a few standing cards with a picture of blades (Battle/LandGrass.cpp, T_LandGrass.png), and
// most of a card is empty air. On foot in a meadow the graphics chip looked through some seven pictures' worth of such
// cards, a quarter of it over the clumps and at their upper corners, where no blade ever stands. LandGrass::DrawIn draws
// the cards' outer points in to the blades, by the outlines of Battle/LandGrassCuts.h
// (Tools/land_look/make_grass_cuts.py): no point, no triangle and no draw more, the blades where they were.
//
// The mechanics are held by Tools/land_grass_cuts/run.sh on the game's own LandGrass. Here stands what they rest on: the
// outlines are the picture's own (the picture is read here, so one painted anew without make_grass_cuts.py run again
// fails), every grid the cards are laid in has its outline, and the cards are drawn in only after they are measured,
// since the crops' height, their cover and how far off things are drawn come of that measure.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { existsSync, readFileSync } from 'node:fs';
// @ts-ignore (node's own module: the picture is a PNG)
import { inflateSync } from 'node:zlib';
import { describe, expect, it } from 'vitest';

const root = 'unreal/TheaterCommand';
const read = (name: string): string => readFileSync(`${root}/${name}`, 'utf8') as string;
const cuts = read('Source/TheaterCommand/Battle/LandGrassCuts.h');
const grass = read('Source/TheaterCommand/Battle/LandGrass.cpp');
const field = read('Source/TheaterCommand/Battle/LandField.cpp');

interface Cell { name: string; left: number; top: number; wide: number; high: number }
const cells: Cell[] = [...grass.matchAll(/\b(\w+)\{ (\d+), (\d+), (\d+), (\d+), [\d.]+ \}/g)].map((m) => ({
  name: m[1]!, left: Number(m[2]), top: Number(m[3]), wide: Number(m[4]), high: Number(m[5]),
}));

interface Cut { cell: Cell; bends: number; folds: number; at: [number, number][] }
const outlines: Cut[] = [...cuts.matchAll(/^\t\t\{ (\d+), (\d+), (\d+), (\d+), \{ (.*) \} \}, \/\/ (\w+):/gm)].map((m) => ({
  cell: cells.find((c) => c.left === Number(m[1]) && c.top === Number(m[2]) && c.name === m[6])!,
  bends: Number(m[3]),
  folds: Number(m[4]),
  at: [...m[5]!.matchAll(/\{ ([\d.]+)f, ([\d.]+)f \}/g)].map((p) => [Number(p[1]), Number(p[2])] as [number, number]),
}));

/** A PNG's alpha (8 bits, RGBA, not interlaced), a byte a pixel. */
function alphaOf(file: string): { side: number; alpha: Uint8Array } {
  const all = readFileSync(file) as Uint8Array;
  const view = new DataView(all.buffer, all.byteOffset, all.byteLength);
  const wide = view.getUint32(16), high = view.getUint32(20);
  expect([wide, high, all[24], all[25], all[28]]).toEqual([2048, 2048, 8, 6, 0]);
  const parts: Uint8Array[] = [];
  for (let p = 8; p < all.length;) {
    const long = view.getUint32(p);
    if (String.fromCharCode(...all.subarray(p + 4, p + 8)) === 'IDAT') parts.push(all.subarray(p + 8, p + 8 + long));
    p += 12 + long;
  }
  const packed = new Uint8Array(parts.reduce((n, q) => n + q.length, 0));
  let to = 0;
  for (const q of parts) {
    packed.set(q, to);
    to += q.length;
  }
  const raw = inflateSync(packed) as Uint8Array, line = wide * 4;
  const alpha = new Uint8Array(wide * high), last = new Uint8Array(line), now = new Uint8Array(line);
  for (let y = 0; y < high; y++) {
    const from = y * (line + 1), how = raw[from]!;
    for (let x = 0; x < line; x++) {
      const a = x >= 4 ? now[x - 4]! : 0, b = last[x]!, c = x >= 4 ? last[x - 4]! : 0;
      let guess = 0;
      if (how === 1) guess = a;
      else if (how === 2) guess = b;
      else if (how === 3) guess = (a + b) >> 1;
      else if (how === 4) {
        const p = a + b - c, pa = Math.abs(p - a), pb = Math.abs(p - b), pc = Math.abs(p - c);
        guess = pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
      }
      now[x] = raw[from + 1 + x]! + guess;
    }
    for (let x = 0; x < wide; x++) alpha[y * wide + x] = now[x * 4 + 3]!;
    last.set(now);
  }
  return { side: wide, alpha };
}

describe('the grass\'s cards drawn in to their blades', () => {
  it('every grid the cards are laid in has its outline, its folds and bends where they were', () => {
    // (bends, folds: the corn's cards are flat and bent, the tall ones bowed and bent, the short ones bowed; young corn's
    // drill row and the paddy's sheaves are plain cards)
    const wanted = [
      ...['CornA', 'CornB'].map((c) => `${c} 2 1`),
      ...['TallA', 'TallB', 'Feather', 'Weeds'].map((c) => `${c} 2 2`),
      ...['ShortA', 'ShortB', 'SwardA', 'SwardB', 'Flowers'].map((c) => `${c} 1 2`),
      ...['SwardA', 'SwardB', 'HillA', 'HillB'].map((c) => `${c} 1 1`),
    ];
    expect(outlines.map((o) => `${o.cell.name} ${o.bends} ${o.folds}`).sort()).toEqual(wanted.sort());
    for (const o of outlines) {
      const row = o.folds + 1;
      expect(o.at.length, o.cell.name).toBe(row * (o.bends + 1));
      for (let k = 0; k <= o.bends; k++)
        for (let e = 0; e <= o.folds; e++) {
          const [u, t] = o.at[row * k + e]!;
          // (a fold's points stay on the fold, a bend's on the bend, and a corner in its own flat part)
          if (o.folds === 2 && e === 1) expect(u).toBe(0.5);
          else if (e === 0) expect(u).toBeLessThanOrEqual(0.5);
          else expect(u).toBeGreaterThanOrEqual(0.5);
          if (o.bends === 2 && k === 1) expect(t).toBe(0.5);
          else if (k === 0) expect(t).toBeLessThanOrEqual(0.5);
          else expect(t).toBeGreaterThanOrEqual(0.5);
          expect(Math.min(u, t)).toBeGreaterThanOrEqual(0);
          expect(Math.max(u, t)).toBeLessThanOrEqual(1);
        }
    }
  });

  it('no blade of the picture lies outside its card\'s outline (else run make_grass_cuts.py again)', () => {
    const { side, alpha } = alphaOf(`${root}/Tools/land_look/T_LandGrass.png`);
    for (const o of outlines) {
      const c = o.cell, row = o.folds + 1;
      const quads: [number, number][][] = [];
      for (let k = 0; k < o.bends; k++)
        for (let e = 0; e < o.folds; e++) quads.push([o.at[row * k + e]!, o.at[row * k + e + 1]!, o.at[row * (k + 1) + e + 1]!, o.at[row * (k + 1) + e]!]);
      const outside = (u: number, t: number): boolean => quads.every((q) => q.some(([ax, ay], k) => {
        const [bx, by] = q[(k + 1) % 4]!;
        return (bx - ax) * (t - ay) - (by - ay) * (u - ax) < -1e-6;
      }));
      let lost = 0, blades = 0;
      for (let y = c.top; y < c.top + c.high; y++) {
        const t = Math.min(1, Math.max(0, (c.top + c.high - 1.5 - y - 0.5) / (c.high - 3)));
        for (let x = c.left; x < c.left + c.wide; x++) {
          if (alpha[y * side + x]! < 128) continue;
          blades++;
          if (outside(Math.min(1, Math.max(0, (x + 0.5 - c.left - 1.5) / (c.wide - 3))), t)) lost++;
        }
      }
      expect(blades, c.name).toBeGreaterThan(5000);
      expect(lost, `${c.name}, ${o.bends} by ${o.folds}`).toBe(0);
    }
  });

  it('the cards are drawn in when they have been measured, and only the grass\'s', () => {
    const measured = field.indexOf('for (BaseMesh& B : Bases) Measure(B);');
    const drawn = field.search(/for \(BaseMesh& B : Bases\)\s*if \(B\.bGrass\) LandGrass::DrawIn\(B\.Cards\);/);
    expect(measured).toBeGreaterThan(-1);
    expect(drawn).toBeGreaterThan(measured);
    expect(drawn - measured).toBeLessThan(80);
    expect(field.match(/DrawIn\(/g)!.length).toBe(1);
    expect(existsSync(`${root}/Tools/land_grass_cuts/run.sh`)).toBe(true);
  });
});
