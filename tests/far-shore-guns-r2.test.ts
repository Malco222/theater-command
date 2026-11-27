// The shore guns and the staff keeping to fleets with an order on the far chart (release 2; the join of the shore guns
// onto the Play line, 27 November 2026). The far chart brings stances, staffs and paths the shore guns were not built
// with: a fleet in passage to a new base, the Pacific's hops, the book's dated base moves for a player's fleets, the
// plan's strike flown as he declares war. Each is read here with the switches on as the rest of the Play line reads it.
// Off, nothing here is read (the identity kit holds the whole save to that, month by month).
import { vi } from 'vitest';
vi.hoisted(() => { (globalThis as any).TC_FAR = 1; });

import { beforeAll, describe, expect, it } from 'vitest';
import { setShoreGuns, whyNotBombard } from '../src/campaign/fleets';
import { assess, atWar, createGame, relocate, resolveBattle } from '../src/campaign/game';
import { gunfireOver } from '../src/campaign/gunfire';
import { setHeavySeas } from '../src/campaign/heavyseas';
import { inPassage, passageWhy } from '../src/campaign/navy';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { humanUp, orderRebase, stepAI } from '../src/campaign/turn';
import type { Corps, Fleet, Game, Region } from '../src/campaign/types';

/** Japan at the table on the far chart, at war with China from the start (seed 3: September 1939), in its month. */
let japanText = '';
beforeAll(() => {
  const g = startOpen(createGame(3, 'JAP'));
  for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
  japanText = saveGame(g);
}, 120_000);
const japan = (): Game => loadGame(japanText)!;
const named = (g: Game, nat: string, name: string): Fleet => g.fleets.find((f) => f.nat === nat && f.name === name)!;

describe('a fleet in passage gives no gunfire from the sea (the shore guns, ruling 3, on the far chart)', () => {
  /**
   * The Combined Fleet ordered to move its base to Canton, beyond a month's steaming: it is in passage on a sea off the
   * Chinese coast, and a Japanese corps attacks a coastal province of China's on that sea. `passage` false: the same
   * fleet on patrol on that sea instead, the control.
   */
  function battle(passage: boolean): { g: Game; f: Fleet; r: Region; jap: Corps } {
    const g = japan();
    setShoreGuns(g, true);
    setHeavySeas(g, false);
    const f = named(g, 'JAP', 'Combined Fleet');
    expect(orderRebase(g, f.id, g.byName['Canton'].id)).toBe(true);
    expect(inPassage(f)).toBe(true);
    if (!passage) { f.stance = 'patrol'; delete f.passage; }
    const r = g.regions.find((x) => x.seas.includes(f.zone) && atWar(g, 'JAP', x.ctrl) && x.nb.some((j) => g.regions[j].ctrl === 'JAP'))!;
    expect(r).toBeDefined();
    const from = r.nb.map((j) => g.regions[j]).find((x) => x.ctrl === 'JAP')!;
    const jap = g.corps.find((c) => c.nat === 'JAP' && !c.dead && c.kind === 'inf')!;
    relocate(g, jap, from);
    jap.org = 0.9;
    const foe = g.corps.find((c) => c.nat === r.ctrl && !c.dead && c.kind === 'inf');
    if (foe) relocate(g, foe, r);
    f.ready = 1;
    delete f.fired;
    return { g, f, r, jap };
  }

  it('on patrol on that sea it fires for the attack (the control)', () => {
    const { g, f, r, jap } = battle(false);
    const gf = gunfireOver(g, new Set(['JAP']), new Set([r.ctrl]), r, {}, null)!;
    expect(gf.att.fleets.map((k) => k.id)).toContain(f.id);
    expect(assess(g, [jap], r).lines.find((l) => l.label === 'Gunfire from the sea')?.value).toMatch(/Combined Fleet/);
  });

  it('in passage it is only crossing: it neither fires nor is named on the card, and the battle books nothing from it', () => {
    const { g, f, r, jap } = battle(true);
    // (Refused every other order on its way, as the shelling of that same coast is.)
    expect(whyNotBombard(g, f, r, 'troops')).toBe(passageWhy(g, f));
    const gf = gunfireOver(g, new Set(['JAP']), new Set([r.ctrl]), r, {}, null)!;
    expect(gf.att.fleets.map((k) => k.id)).not.toContain(f.id);
    expect(gf.att.held.map((k) => k.id)).not.toContain(f.id);
    expect(assess(g, [jap], r).lines.find((l) => l.label === 'Gunfire from the sea')?.value ?? '').not.toMatch(/Combined Fleet/);
    resolveBattle(g, [jap], r);
    expect(f.fired).toBeUndefined();
    expect(f.ready).toBe(1);
    expect(inPassage(f)).toBe(true);
  });
});
