/**
 * Two distance tests for the places where the land battle asks thousands of times a step "is he nearer than that?".
 *
 * Math.hypot is slow on the Mac's script engine (it scales its terms to keep out of overflow), and most of these answers
 * are plain from the squares. But the battles are pinned to the last bit, and a square's rounding is not hypot's: so
 * hypot itself is still asked within a billionth of the limit, and the answer is always the one it would give.
 */
const UNDER = 1 - 1e-9, OVER = 1 + 1e-9;

/** Math.hypot(dx, dy) < r, for r over 0. */
export const nearer = (dx: number, dy: number, r: number): boolean => {
  const d2 = dx * dx + dy * dy, r2 = r * r;
  return d2 < r2 * UNDER || (d2 <= r2 * OVER && Math.hypot(dx, dy) < r);
};

/** Math.hypot(dx, dy) > r, for r over 0. */
export const farther = (dx: number, dy: number, r: number): boolean => {
  const d2 = dx * dx + dy * dy, r2 = r * r;
  return d2 > r2 * OVER || (d2 >= r2 * UNDER && Math.hypot(dx, dy) > r);
};
