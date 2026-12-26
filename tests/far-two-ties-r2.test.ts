// Two clients of two patrons in one war (far.ts clientMonth): Manchukuo beside Japan, Mongolia beside the Soviet Union.
// Trying to break the game, 26 December 2026: Manchukuo went to war with the Soviet Union while Japan stood aside. Every
// month after, Mongolia came in beside its patron and went out again for Japan's peace, round after round, and the month's
// report told the same war five times over, above the towns that were lost.
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as Record<string, unknown>).TC_FAR = 1; });

import { describe, expect, it } from 'vitest';
import { clientMonth } from '../src/campaign/far';
import { createGame, setWar } from '../src/campaign/game';
import { signPeace } from '../src/campaign/diplomacy';
import { startOpen } from '../src/campaign/staff';
import type { Game } from '../src/campaign/types';

const start = (): Game => startOpen(createGame(17, 'MAN'));
const said = (g: Game, from: number): string[] => g.headlines.slice(from).map((h) => h.text);

describe('two ties that pull on one war', () => {
  it('a client at war with the other patron while its own stands aside: the other client comes in once, and stays in', () => {
    const g = start();
    setWar(g, 'MAN', 'SOV');
    g.flags['war:MAN:SOV'] = g.turn;
    const from = g.headlines.length;
    clientMonth(g);
    expect(said(g, from)).toEqual(['Mongolia is at war with Manchukuo, beside the Soviet Union.']);
    expect(g.nations.MGL.atWar).toContain('MAN');
    expect(g.nations.JAP.atWar).not.toContain('SOV');
    const next = g.headlines.length;
    g.turn++;
    clientMonth(g);
    expect(said(g, next)).toEqual([]);
    expect(g.nations.MAN.atWar).toContain('MGL');
  });

  it('and goes out with its patron\'s peace, as before', () => {
    const g = start();
    setWar(g, 'MAN', 'SOV');
    g.flags['war:MAN:SOV'] = g.turn;
    clientMonth(g);
    g.turn++;
    signPeace(g, 'MAN', 'SOV');
    const from = g.headlines.length;
    clientMonth(g);
    expect(g.nations.MAN.atWar).not.toContain('MGL');
    expect(said(g, from).filter((x) => /Mongolia/.test(x))).toHaveLength(1);
  });

  it('with both patrons at war all four are, and one patron\'s peace ends every war the ties made', () => {
    const g = start();
    setWar(g, 'JAP', 'SOV');
    clientMonth(g);
    for (const [a, b] of [['MAN', 'SOV'], ['MAN', 'MGL'], ['MGL', 'JAP']]) expect(g.nations[a].atWar, `${a} ${b}`).toContain(b);
    g.turn++;
    signPeace(g, 'JAP', 'SOV');
    clientMonth(g);
    for (const [a, b] of [['MAN', 'SOV'], ['MAN', 'MGL'], ['MGL', 'JAP']]) expect(g.nations[a].atWar, `${a} ${b}`).not.toContain(b);
  });
});
