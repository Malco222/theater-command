import { describe, expect, it } from 'vitest';
import { farther, nearer } from '../src/battle/land/nearer';
import { Rng } from '../src/core/rng';

// The land battle's quick distance tests must give Math.hypot's own answer to the last bit: battles are pinned on it.
describe('the quick distance tests (src/battle/land/nearer.ts)', () => {
  const limits = [0.1, 0.4, 1.1, 1.5, 1.6, 2, 3.5, 5, 16, 120];
  const agree = (dx: number, dy: number, r: number): void => {
    const d = Math.hypot(dx, dy);
    if (nearer(dx, dy, r) !== d < r || farther(dx, dy, r) !== d > r) throw new Error(`${dx}, ${dy} against ${r}: hypot ${d}`);
  };
  it('agree with Math.hypot anywhere about the limit', () => {
    const rng = new Rng(1944);
    for (const r of limits) for (let i = 0; i < 20000; i++) agree((rng.next() * 3 - 1.5) * r, (rng.next() * 3 - 1.5) * r, r);
  });
  it('agree with it within a hair of the limit, where a square rounds its own way', () => {
    const rng = new Rng(1945);
    for (const r of limits) for (let i = 0; i < 20000; i++) {
      const a = rng.next() * 2 * Math.PI, k = 1 + (rng.next() - 0.5) * 10 ** -(8 + 8 * rng.next());
      agree(Math.sin(a) * r * k, Math.cos(a) * r * k, r);
    }
  });
  it('agree with it on the limit itself and on one spot', () => {
    for (const r of limits) { agree(r, 0, r); agree(0, -r, r); agree(0, 0, r); agree(r * 0.6, r * 0.8, r); }
    expect(nearer(3, 4, 5)).toBe(false);
    expect(farther(3, 4, 5)).toBe(false);
  });
});
