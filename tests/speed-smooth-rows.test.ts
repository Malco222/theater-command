// FCampaignTerrain::Smooth (the 3D game's campaign map: the ground's fields, and the weather's sky over the whole
// world, 2315 by 1274). Down the columns it walked the field a column at a time, each step a row on in memory; it
// walks a row at a time now, each column's running sum kept in a row of sums. Held here: the two walks give the same
// field to the bit (the same single-precision sums in the same order, tried on fields of every kind), and the 3D
// game's source is the second walk.
// @ts-ignore (node's own module: the test reads the 3D game's sources from the tree)
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';

const f = Math.fround; // (one single-precision step, as the 3D game takes it)
const clamp = (x: number, lo: number, hi: number) => Math.max(Math.min(x, hi), lo); // (as FMath::Clamp)
/** The same to the bit: by the numbers' own bits, not by their worth (which calls 0 and -0 the same). */
const sameBits = (a: Float32Array, b: Float32Array): boolean => {
  const x = new Uint32Array(a.buffer), y = new Uint32Array(b.buffer);
  return x.length === y.length && x.every((bits, at) => bits === y[at]);
};

/** Along the rows, into Temp: the half of the pass that was left as it was. */
function alongRows(field: Float32Array, temp: Float32Array, columns: number, rows: number, radius: number, norm: number): void {
  for (let j = 0; j < rows; j++) {
    const at = j * columns;
    let sum = 0;
    for (let k = -radius; k <= radius; k++) sum = f(sum + field[at + clamp(k, 0, columns - 1)]);
    for (let i = 0; i < columns; i++) {
      temp[at + i] = f(sum * norm);
      sum = f(sum + f(field[at + Math.min(i + radius + 1, columns - 1)] - field[at + Math.max(i - radius, 0)]));
    }
  }
}

/** The walk as it was: a column at a time. */
function smoothByColumns(field: Float32Array, columns: number, rows: number, radius: number, passes: number): void {
  const temp = new Float32Array(field.length);
  const norm = f(1 / (2 * radius + 1));
  for (let pass = 0; pass < passes; pass++) {
    alongRows(field, temp, columns, rows, radius, norm);
    for (let i = 0; i < columns; i++) {
      let sum = 0;
      for (let k = -radius; k <= radius; k++) sum = f(sum + temp[clamp(k, 0, rows - 1) * columns + i]);
      for (let j = 0; j < rows; j++) {
        field[j * columns + i] = f(sum * norm);
        sum = f(sum + f(temp[Math.min(j + radius + 1, rows - 1) * columns + i] - temp[Math.max(j - radius, 0) * columns + i]));
      }
    }
  }
}

/** The walk as it is: a row at a time, every column's sum kept. */
function smoothByRows(field: Float32Array, columns: number, rows: number, radius: number, passes: number): void {
  const temp = new Float32Array(field.length);
  const sums = new Float32Array(columns);
  const norm = f(1 / (2 * radius + 1));
  for (let pass = 0; pass < passes; pass++) {
    alongRows(field, temp, columns, rows, radius, norm);
    sums.fill(0);
    for (let k = -radius; k <= radius; k++) {
      const row = clamp(k, 0, rows - 1) * columns;
      for (let i = 0; i < columns; i++) sums[i] = f(sums[i] + temp[row + i]);
    }
    for (let j = 0; j < rows; j++) {
      const out = j * columns, coming = Math.min(j + radius + 1, rows - 1) * columns, going = Math.max(j - radius, 0) * columns;
      for (let i = 0; i < columns; i++) {
        field[out + i] = f(sums[i] * norm);
        sums[i] = f(sums[i] + f(temp[coming + i] - temp[going + i]));
      }
    }
  }
}

describe('the ground\'s smoothing, walked a row at a time', () => {
  it('gives the same field to the bit as the walk a column at a time', () => {
    let seed = 20261224;
    const next = () => (seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0) >>> 8;
    let cases = 0, moved = 0;
    for (const [columns, rows] of [[1, 1], [1, 7], [7, 1], [2, 2], [3, 5], [17, 4], [64, 64], [257, 131], [386, 213]]) {
      for (const radius of [1, 2, 3, 6, 9, 40]) {
        for (const passes of [1, 2, 3]) {
          for (let kind = 0; kind < 4; kind++) {
            const a = new Float32Array(columns * rows);
            for (let p = 0; p < a.length; p++) {
              const r = next();
              a[p] = kind === 0 ? (r % 3 === 0 ? 1 : 0) // noughts and ones, as the sky's fields are
                : kind === 1 ? (r & 0xffff) / 65535 // shares
                : kind === 2 ? ((r & 0xfffff) - 524288) * 0.37 // heights, of both signs
                : r % 97 === 0 ? 1.0e6 : (r & 0xff) * 1.0e-3; // a few huge among small, as a field of distances has
            }
            const b = Float32Array.from(a), before = Float32Array.from(a);
            smoothByColumns(a, columns, rows, radius, passes);
            smoothByRows(b, columns, rows, radius, passes);
            expect(sameBits(b, a), `${columns} by ${rows}, radius ${radius}, ${passes} passes, kind ${kind}`).toBe(true);
            cases++;
            if (!sameBits(a, before)) moved++;
          }
        }
      }
    }
    expect(cases).toBe(648);
    expect(moved).toBeGreaterThan(500); // (the smoothing does change the fields: the check is not of fields left alone)
  });

  it('is the walk in the 3D game\'s source', () => {
    const terrain = readFileSync('unreal/TheaterCommand/Source/TheaterCommand/Campaign/CampaignTerrain.cpp', 'utf8');
    const from = terrain.indexOf('void FCampaignTerrain::Smooth(TArray<float>& Field, int32 Columns, int32 Rows, int32 Radius, int32 Passes)');
    expect(from).toBeGreaterThan(-1);
    const smooth = terrain.slice(from, terrain.indexOf('\n}\n', from));
    // (each column's sum begun with the same rows in the same order, then moved on by the same two)
    expect(smooth).toContain('for (int32 K = -Radius; K <= Radius; ++K)\n\t\t{\n\t\t\tconst float* Row = Temp.GetData() + FMath::Clamp(K, 0, Rows - 1) * Columns;\n\t\t\tfor (int32 I = 0; I < Columns; ++I)\n\t\t\t{\n\t\t\t\tSums[I] += Row[I];');
    expect(smooth).toContain('const float* Coming = Temp.GetData() + FMath::Min(J + Radius + 1, Rows - 1) * Columns;');
    expect(smooth).toContain('const float* Going = Temp.GetData() + FMath::Max(J - Radius, 0) * Columns;');
    expect(smooth).toContain('Out[I] = Sums[I] * Norm;\n\t\t\t\tSums[I] += Coming[I] - Going[I];');
    // (and no walk a column at a time is left beside it)
    expect(smooth).not.toMatch(/Field\[J \* Columns \+ I\]/);
    // (along the rows it is as it was)
    expect(smooth).toContain('Dst[I] = Sum * Norm;\n\t\t\t\tSum += Src[FMath::Min(I + Radius + 1, Columns - 1)] - Src[FMath::Max(I - Radius, 0)];');
  });
});
