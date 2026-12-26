// HAND IT TO THE STAFF once bombs have fallen (the air battle tester, 26 December 2026): the battle's own throws for the
// railway, for a factory and for each class of ship go on standing. The staff threw afresh for all the bombs, so a player
// whose bombs had missed got a second chance for the asking, and the screen promised it to him.
import { describe, expect, it } from 'vitest';
import { launchRaid, planRaid, raidTargets } from '../src/campaign/airwar';
import { createGame, setWar } from '../src/campaign/game';
import { loadGame, saveGame } from '../src/campaign/save';
import { startOpen } from '../src/campaign/staff';
import { airBattle, type AirSim } from '../src/battle/air/sim';
import { airTicket, foughtAir, raidGroups } from '../src/battle/air/ticket';

const BASE = (() => { const g = startOpen(createGame(7, 'UK')); setWar(g, 'UK', 'GER'); return saveGame(g); })();
const coming = (s: AirSim): boolean => s.units.some((u) => u.side === 'att' && u.air === 'bmr' && u.n > 0 && !u.dropped && !u.jettisoned && u.state === 'steady');

/** The k-th raid on Bremen, or null where the raid was over before its bombs were down. */
function raid(k: number, until: (s: AirSim) => boolean) {
  const g = loadGame(BASE)!;
  g.flags.airBattles = k;
  const t = raidTargets(g, 'bomb', 'UK').find((x) => planRaid(g, 'bomb', x.id, undefined, 'UK').place === 'Bremen')!;
  const ids = raidGroups(g, 'bomb', t.id, 'UK'), ticket = structuredClone(airTicket(g, 'bomb', t.id, ids, 'UK').ticket!);
  ticket.seed = 100 + k;
  // Every raid has an even chance on the railway if all its bombers bomb, so that the throw decides.
  ticket.place.bombs = { ...ticket.place.bombs!, rail: { scale: ticket.place.forecast.through * ticket.place.bombs!.hit * 2, most: 1, stop: 0 } };
  const open = (): AirSim => { const s = airBattle(structuredClone(ticket), { show: false }); s.ai.def = true; while (!s.over && !until(s)) s.step(); return s; };
  return { g, target: t.id, ids, open };
}

describe('handed to the staff', () => {
  it('after the bombs: the line is cut if it was cut, stays whole if it was missed, and the chance says so', () => {
    let cut = 0, whole = 0;
    for (let k = 0; k < 24; k++) {
      const s = raid(k, (x) => x.droppedNow() > 0 && !coming(x)).open();
      if (s.over) continue;
      const was = s.score().cut, chance = s.staffChance();
      // With every bomb down and the line whole nothing big is left to hope for: only what has been won and lost counts.
      if (was) cut++; else { whole++; if (s.score().ratio < 0.7) expect(chance, `raid ${k}`).toBeLessThan(0.25); }
      expect(s.command({ do: 'dice' }, 'att')).toBe(true);
      const o = s.outcome();
      expect(o.railCut).toBe(was);
      expect(o.rolls!.rail! < 0.5 || !was).toBe(true);
      if (was) expect(o.rolls!.rail).toBe(0);
      else expect(o.rolls!.rail).toBeGreaterThan(0);
      expect(foughtAir(o).rolls).toEqual(o.rolls);
    }
    expect(cut).toBeGreaterThan(2);
    expect(whole).toBeGreaterThan(5);
  });

  it('before a bomb has fallen: the staff throw their own dice, as for any raid they settle', () => {
    const { g, target, ids, open } = raid(1, () => true), s = open();
    expect(s.droppedNow()).toBe(0);
    s.command({ do: 'dice' }, 'att');
    expect(s.outcome().rolls).toEqual({});
    const plain = launchRaid(loadGame(saveGame(g))!, 'bomb', target, ids, 'UK')!, handed = launchRaid(g, 'bomb', target, ids, 'UK', foughtAir(s.outcome()))!;
    expect(handed.result).toBe(plain.result);
    expect(handed.level).toBe(plain.level);
  });
});
