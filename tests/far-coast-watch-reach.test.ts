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
import { NAVY, coastReport, whyNotLand } from '../src/campaign/navy';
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
// (Told on a card, or in the month's news under a title of its own where his fighters hold the sky and nobody can cross.)
const warned = (g: Game): string[] => g.headlines.filter((h) => (h.warn === 'Coast watch' || /^Coast watch: /.test((h as { head?: string }).head ?? '')) && h.nat === 'JAP').map((h) => h.text);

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

  it('then the watch does not warn of a landing on Japan', () => {
    const g = watch(3);
    coastReport(g, 'USA');
    expect(warned(g)).toEqual([]);
  });

  it('once the landing ships are there, it warns, naming the harbour', () => {
    const due = shoreLift(watch(3), 'USA', startOpen(createGame(17, 'JAP')).byName.Kushiro)!.due;
    const g = watch(due);
    expect(shoreLiftOpen(g, 'USA', g.byName.Kushiro)).toBe(true);
    coastReport(g, 'USA');
    const w = warned(g);
    expect(w.length).toBe(1);
    expect(w[0]).toMatch(/^The coast watch reports American shipping gathering at Portland, with troops on the quays/);
    expect(w[0]).not.toMatch(/at Oregon/);
  });
});
