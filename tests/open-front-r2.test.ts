// Armies go where they can advance (release 2; the computer opponent thread's find of 26 December 2026: in a World
// Domination war played on with every seat a computer's, a Soviet Union with 410 divisions traded a few provinces a
// month with a dozen British divisions, 165 of its free divisions standing in provinces whose every enemy neighbour
// lay beyond its stores). src/campaign/openfront.ts and one test in ai.ts advance, behind g.flags.openfront. The gate:
// off, a staff closes up to any stretch of front; on, an empty enemy province beyond a computer country's stores
// draws none of its army, so it closes up to the stretches where it can advance or where enemy troops face it; the
// player's own country keeps the old reading.
// The position is that war in July 1949 (tests/open-front/soviet-union-july-1949.save.gz, nobody playing).
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as unknown as { TC_FAR: number }).TC_FAR = 1; });

import { describe, expect, it } from 'vitest';
import { atWar, createGame, ensureSupply, fights, hostileUnits, pastStores } from '../src/campaign/game';
import { OPENFRONT, openFrontFor, openFrontHelp, openFrontOn, setOpenFront } from '../src/campaign/openfront';
import { loadGame, saveGame } from '../src/campaign/save';
import { fieldCtrl } from '../src/campaign/siege';
import { startOpen } from '../src/campaign/staff';
import { stepAI } from '../src/campaign/turn';
import type { Game } from '../src/campaign/types';
// @ts-ignore node's own module: the tree's type check loads three's types only
import { readFileSync } from 'node:fs';
// @ts-ignore node's own module, as above
import { gunzipSync } from 'node:zlib';
import '../unreal/TheaterCommand/Rules/campaign-bridge';

type Call = (...a: unknown[]) => any;
const TC = (): Record<string, Call> => (globalThis as unknown as { TC: Record<string, Call> }).TC;
const SAVE: string = gunzipSync(readFileSync(new URL('./open-front/soviet-union-july-1949.save.gz', import.meta.url))).toString();
/** That war in July 1949 with nobody playing; 'on' throws the switch. */
const late = (on: boolean): Game => {
  const g = loadGame(SAVE)!;
  g.human = null;
  if (on) expect(setOpenFront(g, true)).toBe(true);
  return g;
};
/**
 * Where a country's free fighting divisions stand: 'empty' in a province of its own whose every enemy neighbour
 * lies beyond its stores and holds no enemy troops, 'faced' where every one lies beyond them and one at least holds
 * enemy troops, 'open' where one at least lies within them.
 */
const doors = (g: Game, nat: string): { empty: number; faced: number; open: number } => {
  ensureSupply(g);
  let empty = 0, faced = 0, open = 0;
  for (const r of g.regions) {
    const free = r.units.filter((c) => c.nat === nat && !c.dead && !c.hold && c.kind !== 'fort' && fights(c)).reduce((t, c) => t + c.divs, 0);
    if (!free) continue;
    const foes = r.nb.map((j) => g.regions[j]).filter((t) => { const lord = fieldCtrl(g, t); return !!lord && atWar(g, nat, lord); });
    if (!foes.length) continue;
    if (!foes.every((t) => pastStores(g, nat, t))) open += free;
    else if (foes.some((t) => hostileUnits(g, t, nat).length > 0)) faced += free;
    else empty += free;
  }
  return { empty, faced, open };
};
const held = (g: Game, nat: string): number => g.regions.filter((r) => r.ctrl === nat).length;
/** Plays whole months with every seat a computer's. */
const play = (g: Game, months: number): void => {
  for (let m = 0; m < months; m++) { const t = g.turn; while (g.turn === t) stepAI(g); }
};

describe('Armies go where they can advance: the switch', () => {
  it('is off in a new campaign, belongs to the open war, keeps nothing in the save, and the Options line changes with it', () => {
    const g = startOpen(createGame(3, null));
    expect(openFrontOn(g)).toBe(false);
    const plain = saveGame(g), quiet = openFrontHelp(g);
    expect(setOpenFront(g, true)).toBe(true);
    expect(openFrontOn(g)).toBe(true);
    expect(openFrontHelp(g)).not.toBe(quiet);
    expect(openFrontHelp(g) + quiet).not.toMatch(/—|flag|staff/);
    expect(setOpenFront(g, false)).toBe(true);
    expect(saveGame(g)).toBe(plain);
    const old = createGame(3, null);
    if (old.flags.open !== 1) expect(setOpenFront(old, true)).toBe(false);
  });

  it('is in the ship list switched on for the update after Saturday 26 December\'s, on the Options shelf of the rivals, and answers its act', () => {
    const src = (f: string): string => readFileSync(`unreal/TheaterCommand/Source/TheaterCommand/${f}`, 'utf8') as string;
    expect(src('Release2Ship.cpp')).toMatch(/\{ TEXT\("openfront"\), EKind::CampaignRule, TEXT\(""\), TEXT\(""\), TEXT\("openfrontrule"\), true,/);
    expect(src('Campaign/CampaignOptionShelves.h')).toContain('{ TEXT("openfrontrule"), TEXT("rivals") }');
    expect(src('Campaign/CampaignPlayerController.cpp').split('openfrontrule').length - 1).toBe(2);
    expect(src('Campaign/CampaignSession.cpp')).toContain('TryGetBoolField(TEXT("openfront"), Out.bOpenFront)');
    expect(src('Campaign/CampaignView.h')).toContain('bool bOpenFront = false;');
    TC().start({ human: 'GER', view: 'grand', seed: 3, world: true });
    expect(TC().view().openfront).toBe(false);
    expect(TC().act('openfrontrule:on').ok).toBe(true);
    expect(TC().view().openfront).toBe(true);
    expect(TC().act('openfrontrule:off').ok).toBe(true);
    expect(TC().view().openfront).toBe(false);
    TC().r2Ship(['openfrontrule']);
    expect(TC().view().openfront).toBe(true);
  });

  it('serves computer countries only, and nobody it is told to leave alone', () => {
    const g = late(true);
    expect(openFrontFor(g, 'SOV')).toBe(true);
    g.human = 'SOV';
    expect(openFrontFor(g, 'SOV')).toBe(false);
    expect(openFrontFor(g, 'UK')).toBe(true);
    g.human = null;
    OPENFRONT.leave.push('SOV');
    try { expect(openFrontFor(g, 'SOV')).toBe(false); } finally { OPENFRONT.leave.pop(); }
    expect(openFrontFor(late(false), 'SOV')).toBe(false);
  });
});

describe('Armies go where they can advance: a Soviet Union whose army stands at borders it cannot cross', () => {
  it('finds most of the free army where every enemy province beside it is empty and lies beyond its stores', () => {
    const d = doors(late(false), 'SOV');
    expect(d.empty).toBeGreaterThan(100);
    expect(d.empty).toBeGreaterThan(2 * d.open);
  });

  it('off, the army stays there and the war stands; on, it leaves for the stretches where it can advance or is faced, and takes ground', () => {
    const off = late(false), on = late(true);
    const start = held(off, 'SOV'), before = doors(off, 'SOV');
    play(off, 3);
    play(on, 3);
    const stood = doors(off, 'SOV'), moved = doors(on, 'SOV');
    // Off: as many stand at the empty borders they may not cross as did, within a fifth.
    expect(stood.empty).toBeGreaterThan(0.8 * before.empty);
    // On: fewer than half of them still do; more stand where the army can advance, and no fewer where enemy troops face it.
    expect(moved.empty).toBeLessThan(0.5 * before.empty);
    expect(moved.open).toBeGreaterThan(1.5 * before.open);
    expect(moved.faced).toBeGreaterThanOrEqual(before.faced);
    // And the ground gained in three months is well beyond what the war gained without it.
    const gainOff = held(off, 'SOV') - start, gainOn = held(on, 'SOV') - start;
    expect(gainOn).toBeGreaterThan(10);
    expect(gainOn).toBeGreaterThanOrEqual(gainOff + 8);
    // The rule keeps nothing of its own: switched off again, the war's flags are those of a war that never had it.
    expect(setOpenFront(on, false)).toBe(true);
    expect(on.flags.openfront).toBeUndefined();
  });

  it('with the switch thrown and taken back before a month is played, that month is the month of a war that never had it', () => {
    const plain = late(false), back = late(true);
    expect(setOpenFront(back, false)).toBe(true);
    play(plain, 1);
    play(back, 1);
    expect(saveGame(back)).toBe(saveGame(plain));
  });
});
