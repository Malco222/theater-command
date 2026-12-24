// The small wrong words of the campaign playtest of 24 December 2026, each through the game's own doorway (display only:
// no war plays out differently).
import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => unknown;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
interface Step { nat: string; note: string }

// The switches the 3D game ships ON (Release2Ship.cpp).
const SHIP: string[] = [];
const cpp = readFileSync(new URL('../unreal/TheaterCommand/Source/TheaterCommand/Release2Ship.cpp', import.meta.url), 'utf8') as string;
for (const m of cpp.matchAll(/\{ TEXT\("(\w+)"\), EKind::CampaignRule, TEXT\("[^"]*"\), TEXT\("(?:[^"\\]|\\.)*"\), TEXT\("([\w:]+)"\), (true|false)/g)) if (m[3] === 'true') SHIP.push(m[2]);

const start = (human: string, more: object = {}): void => { TC().start({ human, view: 'grand', seed: 7, world: true, ship: SHIP, ...more }); TC().r2Ship(SHIP); };
/** The open campaign's save, changed by hand, and opened again. */
// eslint-disable-next-line @typescript-eslint/no-explicit-any
const change = (how: (g: any) => void): void => { const g = JSON.parse((TC().save() as { text: string }).text); how(g); TC().load(JSON.stringify(g)); TC().r2Ship(SHIP); };

describe('the watch of the month names who did it', () => {
  it('ground that changes hands at the month\'s end is told of its new holder, not of the last country to move', () => {
    start('HUN');
    // May 1940 with Poland fallen: as June opens the Soviet Union takes the Baltic states under the pact.
    change((g) => { g.turn = 9; g.nations.POL.alive = false; });
    const { steps } = TC().endMonth() as { steps: Step[] };
    const told = steps.filter((x) => /Estonia|Latvia/.test(x.note));
    expect(told).toHaveLength(1);
    expect(told[0].nat).toBe('SOV');
    expect(told[0].note).toMatch(/^Soviet forces moved into /);
  });
});
