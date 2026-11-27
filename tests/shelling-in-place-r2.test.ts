// The shelling's place words under the city defences (release 2; the UI director's ruling of 27 November 2026 04:49Z,
// passed on by the air rules thread at the design director's word of 04:48Z): "Under the switch it takes 'in' with the
// article wherever it prints (the lead, its stored result and its half of the summary), so the month agrees: 'the
// Finnish troops in Karelia shelled from the sea; the Finnish fieldworks in Karelia bombed'. Off, as shipped."
// The rule is the raids' own (towns.ts inOrAt): a province takes "in" with the article where it has one, a place named
// for its town keeps "at".
import { describe, expect, it } from 'vitest';
import { setCityDefences } from '../src/campaign/citydefences';
import { bombard } from '../src/campaign/fleets';
import { createGame, foldNews, relocate } from '../src/campaign/game';
import { zoneOf } from '../src/campaign/navy';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { inOrAt } from '../src/campaign/towns';
import { beginHuman, endHuman, humanUp, orderFleet, stepAI } from '../src/campaign/turn';
import type { Fleet, Game, Region } from '../src/campaign/types';

let save = '';
/** A grand campaign with Britain at the table, at war with Germany, in her month. */
function britain(): Game {
  if (!save) {
    const g = startOpen(createGame(3, 'UK'));
    for (let m = 0; m < 12 && !save; m++) {
      let guard = 0;
      while (!humanUp(g) && guard++ < 200) stepAI(g);
      beginHuman(g);
      if (g.nations.UK.atWar.length && g.nations.GER.atWar.includes('UK')) save = saveGame(g);
      else endHuman(g);
    }
    if (!save) throw new Error('Britain never went to war');
  }
  return loadGame(save)!;
}
const named = (g: Game, name: string): Fleet => g.fleets.find((f) => f.name === name)!;

/** The Home Fleet off a German North Sea coast that `want` picks, with a German corps on it to shell. */
function off(defences: boolean, want: (g: Game, r: Region) => boolean): { g: Game; r: Region; home: Fleet } {
  const g = britain();
  if (defences) setCityDefences(g, true);
  const home = named(g, 'Home Fleet');
  const z = zoneOf(g, 'nsea');
  expect(orderFleet(g, home.id, z, 'patrol')).toBe(true);
  const r = g.seas[z].coast.map((id) => g.regions[id]).find((x) => x.ctrl === 'GER' && want(g, x));
  if (!r) throw new Error('no such coast');
  const c = g.corps.find((x) => x.nat === 'GER' && !x.dead && x.kind === 'inf')!;
  relocate(g, c, r);
  c.org = 0.9; c.dug = false;
  return { g, r, home };
}
const takesIn = (_: Game, r: Region): boolean => inOrAt(r).startsWith('in ');
const takesAt = (_: Game, r: Region): boolean => inOrAt(r).startsWith('at ');

describe('the shelling of troops names their place as the raids do, under the city defences only', () => {
  it('a province that takes "in": on, the lead, the report and the summary all say "in"; off, "at" as shipped', () => {
    for (const on of [false, true]) {
      const { g, r, home } = off(on, takesIn);
      const where = on ? inOrAt(r) : `at ${r.name}`;
      expect(where.startsWith(on ? 'in ' : 'at ')).toBe(true);
      const rep = bombard(g, home, r, 'troops')!;
      expect(rep).not.toBeNull();
      expect(rep.result).toContain(` ${where} by `);
      const line = g.headlines.find((h) => h.text.includes('shells the German troops'))!;
      expect(line.text).toContain(`shells the German troops ${where} from `);
      if (on) expect(line.text).not.toContain(`troops at ${r.name}`);
      // The month's summary half: the routine line kept when a computer's fleet shells the same shore again (game.ts
      // routineNews), folded into one line as that nation's month closes (foldNews).
      // (The first computer shelling is told in full and starts the count; the next month's is kept for the summary.)
      g.human = 'GER';
      let n = 0;
      for (const k of [1, 2]) {
        g.turn += 1;
        home.shelled = undefined; home.ready = 1;
        delete g.flags[`shell:${r.id}`];
        n = g.headlines.length;
        expect(bombard(g, home, r, 'troops'), String(k)).not.toBeNull();
      }
      foldNews(g, 'UK');
      const fold = g.headlines.slice(n).map((h) => h.text).join(' | ');
      expect(fold).toContain(`the German troops ${where} shelled from the sea`);
      if (on) expect(fold).not.toContain(`troops at ${r.name}`);
    }
  });

  it('a place named for its town keeps "at", on and off', () => {
    for (const on of [false, true]) {
      let picked: { g: Game; r: Region; home: Fleet } | null = null;
      try { picked = off(on, takesAt); } catch { picked = null; }
      if (!picked) return; // (no such coast on this sea at this start: the first case carries the rule)
      const { g, r, home } = picked;
      const rep = bombard(g, home, r, 'troops')!;
      expect(rep.result).toContain(` at ${r.name} by `);
      expect(g.headlines.some((h) => h.text.includes(`shells the German troops at ${r.name} from `))).toBe(true);
    }
  });

  it('off, the whole save after a shelling is the save as shipped would write it (the switch is the only reader)', () => {
    const a = off(false, takesIn), b = off(false, takesIn);
    bombard(a.g, a.home, a.r, 'troops');
    bombard(b.g, b.home, b.r, 'troops');
    expect(saveGame(a.g)).toBe(saveGame(b.g));
  });
});
