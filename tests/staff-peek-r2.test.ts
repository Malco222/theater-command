// Does a computer staff peek? (Release 2, 'The enemy under your fog', src/campaign/staffknows.ts; Brian, 16 December
// 2026: "i dont want them to have an advantage vs the player and have the same type of fog of war impact".) The same
// month is played twice, once as it stands and once with everything a staff cannot know about its enemy marked: whatever
// it orders differently it read off the true map. The long run of the same proof, over whole wars and with the switch off
// for comparison, is tools/general/peek.ts.
import { describe, expect, it } from 'vitest';
import { setStaffFog } from '../src/campaign/staffknows';
import { SIGHT, identify, sightOf } from '../src/campaign/intel';
import { allied, assess, atWar, createGame, declareWar, hostileUnits } from '../src/campaign/game';
import { loadGame, saveGame } from '../src/campaign/save';
import { coastWatch, fronts, startOpen } from '../src/campaign/staff';
import { notTanksAlone, runAI } from '../src/campaign/ai';
import { facesTanks } from '../src/campaign/tech';
import { beginHuman, humanUp, stepAI } from '../src/campaign/turn';
import type { Corps, Game, Region } from '../src/campaign/types';

/** A grand campaign France leads (seed 3), her first month open, at war with Germany, the staffs under the fog. */
function opened(): Game {
  const g = startOpen(createGame(3, 'FRA'));
  for (let k = 0; !humanUp(g) && k < 80; k++) stepAI(g);
  beginHuman(g);
  if (!atWar(g, 'FRA', 'GER')) declareWar(g, 'GER', 'FRA');
  setStaffFog(g, true);
  return g;
}
const clone = (g: Game): Game => loadGame(saveGame(g))!;
/** French field corps standing where Germany's side sees this much. */
const frenchAt = (g: Game, sight: number): Corps[] => {
  const s = sightOf(g, 'GER');
  return g.corps.filter((c) => c.nat === 'FRA' && !c.dead && c.kind !== 'fort' && c.reg >= 0 && s[c.reg] === sight);
};
const sums = (g: Game, nat: string): string => fronts(g, nat).map((f) => `${f.key}:${f.edge.length}:${f.def.toFixed(6)}:${f.threat.toFixed(6)}:${f.ratio.toFixed(6)}`).join('|');

describe('what the player is not shown, a staff is not shown', () => {
  /** France's whole army out of Germany's sight becomes veteran tanks and gathers in the three unseen provinces nearest the front. */
  const mark = (g: Game): number => {
    const s = sightOf(g, 'GER');
    const steps = new Map<number, number>();
    let ring = g.regions.filter((r) => allied(g, r.ctrl, 'GER')).map((r) => r.id);
    for (let d = 0; ring.length; d++) { for (const id of ring) steps.set(id, d); ring = [...new Set(ring.flatMap((id) => g.regions[id].nb))].filter((j) => !steps.has(j)); }
    const near = g.regions.filter((r) => r.ctrl === 'FRA' && s[r.id] === SIGHT.none).sort((a, b) => (steps.get(a.id) ?? 99) - (steps.get(b.id) ?? 99) || a.id - b.id).slice(0, 3);
    const hidden = frenchAt(g, SIGHT.none).filter((c) => c.town === undefined);
    hidden.forEach((c, i) => {
      const was = g.regions[c.reg], to = near[i % 3];
      was.units.splice(was.units.indexOf(c), 1);
      c.reg = to.id; to.units.push(c);
      c.kind = 'arm'; c.xp = 1; c.org = 1;
    });
    g.supplyDirty = true;
    return hidden.length;
  };
  /** All a country's staff ordered in its month: where every corps of its stands and what it has in the works. */
  const month = (g: Game, nat: string): string => {
    runAI(g, nat);
    return JSON.stringify([g.corps.filter((c) => c.nat === nat && !c.dead).map((c) => [c.id, c.reg, c.hold, c.town]), g.nations[nat].queue, g.nations[nat].tech?.work]);
  };

  it('the marked cards: Germany orders the same month whatever France keeps out of its sight', () => {
    const a = opened(), b = clone(a);
    expect(mark(b)).toBeGreaterThan(5);
    // The marks are there to be seen by anyone who peeks: by the true map this is another war.
    const plainA = clone(a), plainB = clone(b);
    setStaffFog(plainA, false); setStaffFog(plainB, false);
    expect(sums(plainB, 'GER')).not.toBe(sums(plainA, 'GER'));
    for (const nat of ['GER', 'ITA', 'SOV']) expect(sums(b, nat)).toBe(sums(a, nat));
    expect(month(b, 'GER')).toBe(month(a, 'GER'));
  });

  it('his staff\'s plan for a descent is his secret: a coast is watched for it only where the staff knows his plans', () => {
    // (Watched already for a season without fighting, the coast watch would hide the difference: they fought this month.)
    const plan = (g: Game): string => {
      for (const [x, y] of [['GER', 'UK'], ['UK', 'GER']]) g.nations[x].lastFight[y] = g.turn;
      delete g.flags['st:watch:GER'];
      const without = JSON.stringify(coastWatch(g, 'GER'));
      g.flags['st:foe:UK'] = Object.keys(g.nations).indexOf('GER') + 1;
      const withIt = JSON.stringify(coastWatch(g, 'GER'));
      delete g.flags['st:foe:UK']; delete g.flags['st:watch:GER'];
      return without === withIt ? 'same' : 'told';
    };
    const g = opened();
    for (const e of g.nations.GER.atWar) if (e !== 'UK') g.nations[e].sealift = 0;
    expect(atWar(g, 'GER', 'UK')).toBe(true);
    expect(plan(g)).toBe('same');
    setStaffFog(g, false);
    expect(plan(g)).toBe('told');
  });

  it('tanks and trenches are known once their corps are identified, and tanks take infantry along against an army nobody has', () => {
    const g = opened();
    for (const c of g.corps) if (c.kind === 'arm' && atWar(g, c.nat, 'GER')) c.kind = 'mot';
    const foot = (r: Region): Corps[] => g.corps.filter((x) => x.nat === 'GER' && !x.dead && x.kind === 'inf' && x.town === undefined && r.nb.includes(x.reg));
    const c = frenchAt(g, SIGHT.full).find((x) => x.town === undefined && foot(g.regions[x.reg]).length > 1)!;
    c.kind = 'arm';
    expect(facesTanks(g, 'GER')).toBe(false);
    const target = g.regions[c.reg];
    const beside = foot(target), tanks = beside[0];
    tanks.kind = 'arm';
    expect(notTanksAlone(g, [tanks], beside, target)?.length).toBe(2);
    identify(g, hostileUnits(g, target, 'GER'), 'GER');
    expect(facesTanks(g, 'GER')).toBe(true);
    // Everybody there identified, the old rule decides: it is the guns he truly has that count.
    const guns = assess(g, [tanks], target).faced?.antiTank?.strength ?? 0;
    expect(notTanksAlone(g, [tanks], beside, target)?.length).toBe(guns < 0.3 ? 1 : 2);
  });
});
