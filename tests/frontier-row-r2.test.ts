// The chief's list while an army stands on the player's frontier in peacetime (campaign-bridge.ts borderRows). The second
// night of whole campaigns, 26 December 2026: the Soviet Union, April 1941. A card said that 39 German corps stood within
// two marches; the list had one row, "NEXT AIM: A BIGGER ARMY"; in May eleven provinces were gone, Kiev among them, where
// nobody had stood. The army his posts warned him of is now a row for as long as it stands there and is at peace with him.
import { describe, expect, it } from 'vitest';
import { frontierReadings, frontierStanding, setFrontier } from '../src/campaign/frontier';
import { createGame, declareWar } from '../src/campaign/game';
import { quietRowClass } from '../src/campaign/quiet';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import { townName } from '../src/campaign/towns';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
type Row = { k: string; t: string; tip: string; tone?: number };
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const ROW = /ARMY ON YOUR FRONTIER$/;
const rows = (g: Game): Row[] => { TC().load(saveGame(g)); return (TC().view().todo as Row[]).filter((r) => ROW.test(r.t)); };

/** Finland's first month with the frontier posts on: the Soviet corps beside the border are in the player's sight from the start. */
function finland(on = true): Game {
  const g = startOpen(createGame(3, 'FIN'));
  if (on) setFrontier(g, true);
  for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
  beginHuman(g);
  return g;
}

describe('an army on the frontier in peacetime is on the list', () => {
  it('says whose, how many, where and how many of his face them, and changes nothing', () => {
    const g = finland(), was = saveGame(g);
    expect(frontierStanding(g).map((x) => x.nat)).toEqual(['SOV']);
    const r = frontierReadings(g).find((x) => x.nat === 'SOV')!;
    const [row, ...rest] = rows(g);
    expect(rest).toEqual([]);
    expect(row.t.length).toBeLessThanOrEqual(34);
    expect(row.t).toBe('AN ARMY ON YOUR FRONTIER');
    expect(row.tip).toContain(`${r.corps} Soviet corps stand within two marches of your ground`);
    expect(row.tip).toContain(townName(g.regions[r.places[0]]));
    expect(row.tip).toContain('The Soviet Union is at peace with you, and nobody can say what that army is for.');
    expect(row.tone).toBe(1);
    expect(row.k).toMatch(/^goto:\d+$/);
    expect(g.regions[Number(row.k.slice(5))].ctrl).toBe('FIN');
    expect(saveGame(g)).toBe(was);
    // (The card stopped a run of quiet months the month it came: the row that stays stops none.)
    expect(quietRowClass({ k: row.k, t: row.t, tip: row.tip }).id).toBe('frontier');
  });

  it('names a town close behind that frontier which nobody holds, and the press shows it', () => {
    const g = finland(), me = 'FIN';
    const near = g.regions.filter((q) => q.ctrl === me && q.nb.some((j) => g.regions[j].ctrl === 'SOV'));
    const worth = g.regions.filter((q) => q.ctrl === me && q.vp >= 2 && near.some((n) => n.id === q.id || n.nb.includes(q.id))).sort((a, b) => b.vp - a.vp || a.id - b.id);
    expect(worth.length).toBeGreaterThan(0);
    g.corps = g.corps.filter((c) => c.kind === 'fort' || !worth.some((q) => q.id === c.reg));
    const [row] = rows(loadGame(saveGame(g))!);
    expect(row.tip).toContain(`Nobody guards ${townName(worth[0])}`);
    expect(row.tip).toContain(`A press shows you ${townName(worth[0])}.`);
    expect(row.k).toBe(`goto:${worth[0].id}`);
  });

  it('is gone with the posts switched off, and once that country is at war with him', () => {
    expect(rows(finland(false))).toEqual([]);
    const g = finland();
    declareWar(g, 'SOV', 'FIN');
    expect(rows(g)).toEqual([]);
  });

  it('is not there for a country whose whole army is no match for his (Colombia beside America at Panama)', () => {
    const g = finland();
    for (const c of g.corps) if (c.nat === 'FIN' && c.kind !== 'fort') c.divs *= 60;
    expect(frontierStanding(g).map((x) => x.nat)).toEqual(['SOV']);
    expect(rows(g)).toEqual([]);
  });
});
