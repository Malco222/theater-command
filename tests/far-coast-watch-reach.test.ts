// The coast watch warns only of a landing that can truly come, and names a harbour (the Japan playtest of 15 December
// 2026, finding 6: Japan at war with America heard month after month that "American shipping gathering at Oregon"
// could land at Kushiro "as soon as next month", and no landing came). The watch's reach was the sea lane alone; the
// landing rules also count the Pacific's landing ships (pacific.ts shoreLift), and America had none in those waters
// until June 1942. Now the watch asks the landing rules' own count (shoreLiftOpen), and the quay is named by its harbour
// (towns.json 'harbours': Portland for Oregon).
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { describe, expect, it } from 'vitest';
import { addCorps, createGame, setWar } from '../src/campaign/game';
import { NAVY, whyNotLand } from '../src/campaign/navy';
import { shoreLift, shoreLiftOpen } from '../src/campaign/pacific';
import { startOpen } from '../src/campaign/staff';
import { harbourName } from '../src/campaign/towns';
import type { Game } from '../src/campaign/types';

/** Japan at the table, at war with America, with an idle American force on the quay at Oregon. */
function watch(turn: number): Game {
  const g = startOpen(createGame(17, 'JAP'));
  g.turn = turn;
  setWar(g, 'USA', 'JAP');
  const o = g.byName.Oregon;
  for (let k = 0; k < NAVY.watch!.corps; k++) addCorps(g, 'USA', `Quay Corps ${k}`, 'inf', 2, o.id, {});
  g.nations.USA.sealift = Math.max(g.nations.USA.sealift, 3);
  return g;
}

describe('the coast watch and the landing rules agree', () => {
  it('names a harbour, not a state', () => {
    const g = startOpen(createGame(17, 'JAP'));
    expect(harbourName(g.byName.Oregon)).toBe('Portland');
    expect(harbourName(g.byName['Puget Sound'])).toBe('Seattle');
    expect(harbourName(g.byName.Guam)).toBe('Guam');
  });

  it('with no American landing ships in those waters, the landing rules refuse Kushiro and the count says so', () => {
    const g = watch(3);
    const k = g.byName.Kushiro;
    expect(shoreLift(g, 'USA', k)?.of).toBe(0);
    expect(shoreLiftOpen(g, 'USA', k)).toBe(false);
    const c = g.corps.find((x) => x.name === 'Quay Corps 0')!;
    expect(whyNotLand(g, [c], k)).toMatch(/no landing ships in these waters for American troops/);
  });
  // (The watch's own test, that it then gives no warning and later names Portland, comes with the change to navy.ts
  // coastReport: mends/coast-watch-navy.patch in the rules mends' notes, as navy.ts is the thread's own file today.)
});
