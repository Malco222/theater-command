// The bridge's refusals say why, in the rules' own words (the Japan playtest of 15 December 2026, finding 7).
//   7  the fleet strike on a harbour: the rules' reason (whyNotCarrierStrike), never "It cannot strike that harbour now."
// Japan at the table on the whole-world map, in its first month. Words only: nothing in the war moves.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });
import { beforeAll, describe, expect, it } from 'vitest';
import { createGame } from '../src/campaign/game';
import { whyNotCarrierStrike } from '../src/campaign/harbourstrike';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const bridgeGame = (): Game => loadGame(TC().save().text)!;

let base: string;
beforeAll(() => {
  const g = startOpen(createGame(17, 'JAP'));
  for (let k = 0; !humanUp(g) && k < 400; k++) stepAI(g);
  beginHuman(g);
  base = saveGame(g);
}, 120000);
const fresh = (edit?: (g: Game) => void): Game => { const g = loadGame(base)!; edit?.(g); TC().load(saveGame(g)); return g; };

describe('7: the fleet strike refused gives the rules\' reason', () => {
  it('with the rule off, and with it on', () => {
    const g = fresh();
    const mobile = g.fleets.find((f) => f.nat === 'JAP' && f.name === 'Mobile Fleet')!.id, pearl = g.byName['Pearl Harbor'].id;
    const off = TC().act(`fleetstrike:${mobile}:${pearl}`);
    expect(off.ok).toBe(false);
    expect(off.note).toBe("Carrier strikes on harbours are given from a fleet's page only where that is switched on.");
    TC().act('carrierstrikerule:on');
    const on = TC().act(`fleetstrike:${mobile}:${pearl}`);
    expect(on.ok).toBe(false);
    expect(on.note).not.toBe('It cannot strike that harbour now.');
    expect(on.note).toBe(whyNotCarrierStrike(bridgeGame(), mobile, pearl));
  });
});
