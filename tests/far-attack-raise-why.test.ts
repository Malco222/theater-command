// The bridge's refusals say why, in the rules' own words (the Japan playtest of 15 December 2026, finding 9).
//   9  an attack or a raise that is refused says why; a corps with no moves left reads as taking no orders, and why.
// Japan at the table on the whole-world map, in its first month. Words only: nothing in the war moves.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { beforeAll, describe, expect, it } from 'vitest';
import { createGame } from '../src/campaign/game';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;

let base: string;
beforeAll(() => {
  const g = startOpen(createGame(17, 'JAP'));
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  beginHuman(g);
  base = saveGame(g);
}, 120000);
const fresh = (edit?: (g: Game) => void): Game => { const g = loadGame(base)!; edit?.(g); TC().load(saveGame(g)); return g; };

describe('9: an attack and a raise refused say why', () => {
  it('a corps that has spent its moves reads so, and its attack is refused with the reason', () => {
    let id = -1, to = -1;
    const g = fresh((h) => {
      const c = h.corps.find((x) => x.nat === 'JAP' && !x.dead && x.kind !== 'fort' && x.town === undefined
        && h.regions[x.reg].nb.some((j) => h.regions[j].ctrl === 'CHN' && h.regions[j].units.some((u) => !u.dead && u.nat === 'CHN')))!;
      c.ap = 0; id = c.id;
      to = h.regions[c.reg].nb.find((j) => h.regions[j].ctrl === 'CHN' && h.regions[j].units.some((u) => !u.dead && u.nat === 'CHN'))!;
    });
    const unit = TC().view().corps.find((u: { id: number }) => u.id === id);
    // (It can still be picked: the orders that take no move, such as retraining, stay open to it. The refusal below says why it cannot attack.)
    expect(unit.canOrder).toBe(true);
    const out = TC().attack([id], to);
    expect(out.report).toBeFalsy();
    expect(out.note).toBe(`${g.corps.find((c) => c.id === id)!.name} has used its moves this month, and can attack again next month.`);
    // A corps with its moves still reads as taking orders, as before.
    const other = TC().view().corps.find((u: { nat: string; ap: number; kind: string; canOrder: boolean }) => u.nat === 'JAP' && u.ap > 0 && u.kind !== 'fort' && u.canOrder);
    expect(other).toBeTruthy();
  });

  it('a raise the treasury cannot pay for says how far short it is', () => {
    const g = fresh((h) => { h.nations.JAP.pp = 0.01; });
    const out = TC().raise('inf', g.byName.Tokyo.id);
    expect(out.ok).toBe(false);
    expect(out.why).toMatch(/short/);
  });
});
