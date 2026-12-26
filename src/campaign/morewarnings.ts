// More warnings than rows (release 2; the rest of find 5 of the campaign playtest of 24 December 2026). The 3D game draws
// five rows of the chief of staff's list, the red ones first, then the amber, then the plain. Were more red and amber rows
// to stand than it draws, those past the last would never be seen. The last row it draws then speaks for all of them:
// "3 MORE WARNINGS", red if any of them is red, its hover naming each as the list says it, and a press opens the first.
// Today's list makes seven kinds of urgent row at most (his towns besieged, corps without supplies, taken ground that goes
// back, the cabinet's business, an enemy come up to a held line, a corps abroad with its back to the sea, a goal town under
// threat), so six of them would have to stand in one month for this row to be seen. (Since the Pacific playtest of the
// same day three kinds more, forgotten.ts: corps cut off overseas, a row a place, a force ashore with no harbour, and a
// fleet that waits for his order while the enemy is about.)
// Display only: nothing here reads or changes the game.

/** A row of the list with its standing: 2 red, 1 amber, 0 plain. */
export interface WarnedRow { k: string; t: string; tip: string; tone?: number }

/** The list as the screen should get it: `rows` in the list's order, `toneOf` each row's standing, `shown` how many rows are drawn, `say` a title as a sentence. */
export function shareLastRow(rows: WarnedRow[], toneOf: (r: WarnedRow) => number, shown: number, say: (title: string) => string): WarnedRow[] {
  const urgent = rows.filter((r) => toneOf(r) > 0);
  if (urgent.length <= shown) return rows;
  const rest = urgent.slice(shown - 1);
  return [...urgent.slice(0, shown - 1), {
    k: rest[0].k, t: `${rest.length} MORE WARNINGS`, tone: Math.max(...rest.map(toneOf)),
    tip: `More warnings stand than the list has rows, so these share the last: ${rest.map((r) => say(r.t)).join('; ')}. Click to open the first.`,
  }, ...rows.filter((r) => !urgent.includes(r))];
}
